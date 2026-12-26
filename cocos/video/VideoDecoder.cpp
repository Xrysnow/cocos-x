#include "video/NativeFrame.h"
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
#include "video/android/VideoUpload.h"
#endif
#include "VideoDecoder.h"
#include "VideoCommon.h"
#include "VideoColor.h"
#include "ffmpeg/FFDemuxer.h"
#include "ffmpeg/FFFrameQueue.h"
#include "io/core/FileStream.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <limits>

using namespace std;
using namespace cc;
using namespace video;

struct Decoder::FFmpegState
{
	cc::IntrusivePtr<ffmpeg::Demuxer> demuxer;
	cc::IntrusivePtr<ffmpeg::AudioFrameQueue> audioQueue;
	cc::IntrusivePtr<ffmpeg::VideoFrameQueue> videoQueue;
	const AVCodec* pCodecV = nullptr;
	VideoConverter converter;
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
	std::shared_ptr<upload::Pool> uploads;
#endif
	uint8_t* sws_pointers[4] = { nullptr };
	int sws_linesizes[4] = { 0 };
	ffmpeg::frame_ptr pendingFrame;
#if CC_VIDEO_DMABUF
	int sharedSlots = 0;
	ffmpeg::DecoderIO readback;
#endif
#if defined(_WIN32) || CC_VIDEO_LINUX_READBACK
	bool deliveredHardware = false;
#endif
	int64_t startTimestamp = AV_NOPTS_VALUE;
};

cc::IntrusivePtr<Decoder> Decoder::create(const std::string& path)
{
	cc::IntrusivePtr ret{new (std::nothrow) Decoder()};
	if (ret&&ret->open(path))
	{
		return ret;
	}
	return nullptr;
}

bool Decoder::open(const std::string& path)
{
	if (opened)
		return false;

	auto source = io::FileStream::open(path);
	if (!source)
	{
		VERRO("Could not open video file %s (I/O error %d, native %d)",
			path.c_str(), static_cast<int>(source.error.code), source.error.nativeCode);
		return false;
	}
	return openInput(std::move(source.value), path.c_str());
}

cc::IntrusivePtr<Decoder> Decoder::createFromStream(io::StreamPtr source)
{
	cc::IntrusivePtr ret{new (std::nothrow) Decoder()};
	if (ret && ret->openStream(std::move(source)))
	{
		return ret;
	}
	return nullptr;
}

bool Decoder::openStream(io::StreamPtr source)
{
	return !opened && openInput(std::move(source), nullptr);
}

bool Decoder::openInput(io::StreamPtr source, const char* name, bool decodeAudio, const std::atomic<bool>* stop,
	const PlaybackOptions* asyncOptions)
{
	ffmpegState->demuxer = ffmpeg::Demuxer::create(std::move(source), name, stop);
	if (!ffmpegState->demuxer)
		return false;

	// Synchronous clients keep the original FFmpeg selection and CPU output.
	ffmpegState->demuxer->allowHardware = !asyncOptions || asyncOptions->decodePolicy != DecodePolicy::Software;
#if CC_VIDEO_NATIVE_OUTPUT
	// Use a single native-output attempt. Do not try a generic hardware
	// context when the stream is ineligible or native output failed to open.
	if (asyncOptions)
		ffmpegState->demuxer->allowHardware = false;
	if (asyncOptions && asyncOptions->decodePolicy == DecodePolicy::Auto)
		ffmpegState->demuxer->nativeOutput = native::makeReader(asyncOptions->hardwareQueueDepth);
#endif
	idxVideo = ffmpegState->demuxer->getBestVideoStream();
	if (idxVideo >= 0)
		ffmpegState->videoQueue = ffmpeg::VideoFrameQueue::create();
	if (!ffmpegState->videoQueue || !ffmpegState->demuxer->setVideoReceiver(ffmpegState->videoQueue, idxVideo))
	{
		close();
		return false;
	}

	idxAudio = decodeAudio ? ffmpegState->demuxer->getBestAudioStream() : -1;
	if (idxAudio >= 0)
	{
		ffmpegState->audioQueue = ffmpeg::AudioFrameQueue::create();
		if (!ffmpegState->audioQueue)
		{
			close();
			return false;
		}
		ffmpegState->audioQueue->setMaxSize(64);
		// Audio is optional for this silent player. Retain only an opened receiver.
		if (!ffmpegState->demuxer->setAudioReceiver(ffmpegState->audioQueue, idxAudio))
		{
			ffmpegState->audioQueue.reset();
			idxAudio = -1;
		}
	}

	const auto format = ffmpegState->demuxer->getAVFormatContext();
	const auto videoStream = format->streams[idxVideo];
	const auto videoDecoder = ffmpegState->demuxer->getDecoder(idxVideo);
	const auto codec = videoDecoder->getCodecContext();
	ffmpegState->pCodecV = videoDecoder->getCodec();
	rawWidth = codec->width;
	rawHeight = codec->height;
#if CC_VIDEO_DMABUF
	ffmpegState->sharedSlots = asyncOptions && native::canShare(*codec) ?
		nativeQueueDepth(rawWidth, rawHeight, asyncOptions->hardwareQueueDepth) : 0;
	ffmpegState->demuxer->getInputStream(idxVideo)->deferReadback = ffmpegState->sharedSlots != 0;
#endif
	timeBaseV = videoStream->time_base;
	if (timeBaseV.num <= 0 || timeBaseV.den <= 0)
	{
		VERRO("invalid video time base");
		close();
		return false;
	}
	ffmpegState->startTimestamp = videoStream->start_time;
	if (ffmpegState->startTimestamp == AV_NOPTS_VALUE && format->start_time != AV_NOPTS_VALUE)
		ffmpegState->startTimestamp = av_rescale_q(format->start_time, AV_TIME_BASE_Q, timeBaseV);

	videoInfo = ffmpegState->demuxer->getInfo();
	for (size_t i = 0; i < videoInfo.videoStreams.size(); ++i)
	{
		if (videoInfo.videoStreams[i].index == idxVideo)
			idxVideoAtInfo = static_cast<int>(i);
	}
	for (size_t i = 0; i < videoInfo.audioStreams.size(); ++i)
	{
		if (videoInfo.audioStreams[i].index == idxAudio)
			idxAudioAtInfo = static_cast<int>(i);
	}
	opened = true;
	return true;
}

bool Decoder::setup()
{
	return setup(Size(rawWidth, rawHeight));
}

bool Decoder::setup(const Size& target_size)
{
	if (!opened || ffmpegState->sws_pointers[0])
		return false;

	const auto width = static_cast<double>(target_size.width);
	const auto height = static_cast<double>(target_size.height);
	if (!std::isfinite(width) || !std::isfinite(height) ||
		width < 1 || height < 1 || width > INT_MAX || height > INT_MAX)
		return false;

	const auto w = static_cast<int>(width);
	const auto h = static_cast<int>(height);
	if (av_image_alloc(ffmpegState->sws_pointers, ffmpegState->sws_linesizes, w, h, swsFormat, 1) < 0)
	{
		VERRO("can't allocate converted image");
		return false;
	}
	targetSize = Size(w, h);
	return true;
}

bool Decoder::isOpened() const
{
	return opened;
}

void Decoder::resetFrameState()
{
#if defined(_WIN32) || CC_VIDEO_LINUX_READBACK
	ffmpegState->deliveredHardware = false;
#endif
	ffmpegState->pendingFrame.reset();
	pendingTime = 0.0;
	pendingDuration = 0.0;
	currentFrame = -1;
	nextFrame = 0;
	frameTime = -1.0;
	frameDuration = 0.0;
	readError = false;
}

void Decoder::close()
{
	if (opened)
		++generation;
	opened = false;
	resetFrameState();
	initialPosition = true;
	ffmpegState->pCodecV = nullptr;
	ffmpegState->demuxer.reset();
	ffmpegState->videoQueue.reset();
	ffmpegState->audioQueue.reset();
	ffmpegState->converter.reset();
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
	ffmpegState->uploads.reset();
#endif
	av_freep(&ffmpegState->sws_pointers[0]);
	for (auto& ptr : ffmpegState->sws_pointers)
		ptr = nullptr;
	for (auto& linesize : ffmpegState->sws_linesizes)
		linesize = 0;

	rawWidth = rawHeight = 0;
	targetSize = Size::ZERO;
	timeBaseV = {};
	ffmpegState->startTimestamp = AV_NOPTS_VALUE;
	idxVideo = idxAudio = idxVideoAtInfo = idxAudioAtInfo = -1;
	videoInfo = {};
}

Decoder::ReadResult Decoder::fillPendingFrame()
{
	if (readError || ffmpegState->demuxer->isCancelled())
		return ReadResult::Error;
	if (ffmpegState->pendingFrame)
		return ReadResult::FrameReady;

	while (ffmpegState->videoQueue->empty())
	{
		if (ffmpegState->demuxer->isCancelled())
			return ReadResult::Error;
		switch (ffmpegState->demuxer->step())
		{
		case ffmpeg::Demuxer::StepResult::Progress:
			continue;
		case ffmpeg::Demuxer::StepResult::NeedInput:
			return ReadResult::NeedInput;
		case ffmpeg::Demuxer::StepResult::Error:
			readError = true;
			return ReadResult::Error;
		case ffmpeg::Demuxer::StepResult::EndOfStream:
			if (ffmpegState->videoQueue->empty())
				return ReadResult::EndOfStream;
			break;
		}
		break;
	}

	ffmpegState->pendingFrame = ffmpegState->videoQueue->pop();
	if (!ffmpegState->pendingFrame)
	{
		VERRO("video queue did not return a frame");
		readError = true;
		return ReadResult::Error;
	}
	const auto pts = ffmpegState->pendingFrame->best_effort_timestamp;
	if (pts != AV_NOPTS_VALUE)
	{
		if (ffmpegState->startTimestamp == AV_NOPTS_VALUE)
			ffmpegState->startTimestamp = pts;
		const auto ticks = av_sat_sub64(pts, ffmpegState->startTimestamp);
		pendingTime = static_cast<double>(ticks) * av_q2d(timeBaseV);
	}
	else
	{
		// Missing timestamps still allow sequential playback on a nominal timeline.
		pendingTime = currentFrame < 0 ? 0.0 : frameTime + frameDuration;
	}
	pendingDuration = ffmpegState->pendingFrame->duration > 0
		? ffmpegState->pendingFrame->duration * av_q2d(timeBaseV)
		: 1.0 / getVideoFrameRateForPlayer();
	return ReadResult::FrameReady;
}

Decoder::ReadResult Decoder::convertPendingFrame(uint8_t* const* data, const int* stride)
{
	const auto frame = ffmpegState->pendingFrame.get();
	const auto* stream = ffmpegState->demuxer->getAVFormatContext()->streams[idxVideo];
#if CC_VIDEO_DMABUF
	if (frame->format == AV_PIX_FMT_VAAPI && ffmpegState->readback.mapForConversion(
		ffmpegState->demuxer->getDecoder(idxVideo)->getCodecContext(), frame) < 0)
	{
		readError = true;
		return ReadResult::Error;
	}
#endif
	if (!ffmpegState->converter.convert(*frame, *stream->codecpar,
		static_cast<int>(targetSize.width), static_cast<int>(targetSize.height),
		swsFormat, SWS_FAST_BILINEAR, data, stride))
	{
		VERRO("failed to convert video frame");
		readError = true;
		return ReadResult::Error;
	}
	return consumePendingFrame();
}

bool Decoder::hasHardwareDecoder() const
{
#if CC_VIDEO_LINUX_READBACK
	return getVideoDecoderHardwareFormat() != AV_PIX_FMT_NONE;
#else
	return hardwareQueueCapacity() != 0;
#endif
}

#if CC_VIDEO_DMABUF
std::shared_ptr<native::Image> Decoder::shareVideo()
{
	auto* input = ffmpegState->demuxer->getInputStream(idxVideo);
	auto image = native::importFrame(*input->getDecoder()->getCodecContext(), *ffmpegState->pendingFrame,
		*input->getStream()->codecpar);
	if (image)
		consumePendingFrame();
	return image;
}
#endif

int Decoder::hardwareQueueCapacity() const
{
#if CC_VIDEO_DMABUF
	if (hasHardwareDecoder()) return ffmpegState->sharedSlots;
#endif
	return ffmpegState->demuxer ? native::queueCapacity(ffmpegState->demuxer->nativeOutput) : 0;
}

#if defined(_WIN32)
bool Decoder::usesHardwareReadback() const
{
	return d3d::usesReadback(ffmpegState->demuxer->nativeOutput);
}
#endif

bool Decoder::switchToSoftwareVideo()
{
	ffmpegState->pendingFrame.reset();
	if (!ffmpegState->demuxer->switchToSoftwareVideo(idxVideo))
		return false;
	ffmpegState->pCodecV = ffmpegState->demuxer->getDecoder(idxVideo)->getCodec();
	// Even at time zero the old decoder may already have consumed packets.
	initialPosition = false;
	return true;
}

bool Decoder::recoverSoftwareVideo(double failedSeconds, int64_t failedIndex)
{
	// A render failure can refer to an earlier frame than the decoder's head.
	// On a codec error there may be no failed PTS. Resume after the last
	// successful frame, without guessing the next timestamp from the frame rate.
	const bool afterLast = failedSeconds < 0 && !ffmpegState->pendingFrame && currentFrame >= 0;
	const auto target = failedSeconds >= 0 ? failedSeconds :
		std::max(0.0, ffmpegState->pendingFrame ? pendingTime : frameTime);
	const auto index = failedIndex >= 0 ? failedIndex : nextFrame;
	double actual;
	if (!switchToSoftwareVideo() || !seekTime(target, actual))
		return false;
	if (afterLast && actual <= std::nextafter(target, std::numeric_limits<double>::infinity()))
		consumePendingFrame();
	nextFrame = index;
	return true;
}

#if CC_VIDEO_NATIVE_OUTPUT
Decoder::ReadResult Decoder::acquireNativeImage(std::shared_ptr<native::Image>& output, const std::atomic<bool>& stop)
{
	output.reset();
	output = native::acquire(ffmpegState->demuxer->nativeOutput, *ffmpegState->pendingFrame, timeBaseV, stop);
	if (!output)
		return ReadResult::Error;
	return consumePendingFrame();
}
#endif

Decoder::ReadResult Decoder::consumePendingFrame()
{
#if defined(_WIN32)
	ffmpegState->deliveredHardware = ffmpegState->pendingFrame->opaque == &d3d::transferred;
#elif CC_VIDEO_LINUX_READBACK
	ffmpegState->deliveredHardware = ffmpegState->pendingFrame->opaque == &ffmpeg::Hardware::transferred;
#endif
	currentFrame = nextFrame;
	if (nextFrame < INT64_MAX)
		++nextFrame;
	frameTime = pendingTime;
	frameDuration = pendingDuration;
	initialPosition = false;
	ffmpegState->pendingFrame.reset();
	return ReadResult::FrameReady;
}

size_t Decoder::countContainerAudioTracks() const
{
	const auto format = ffmpegState->demuxer->getAVFormatContext();
	size_t count = 0;
	for (unsigned i = 0; i < format->nb_streams; ++i)
		if (format->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO)
			++count;
	return count;
}

Decoder::ReadResult Decoder::readFrame(uint8_t** vbuf)
{
	return readFrameImpl(std::nullopt, vbuf, nullptr);
}

Decoder::ReadResult Decoder::readFrameAt(double seconds, uint8_t** vbuf)
{
	return readFrameImpl(seconds, vbuf, nullptr);
}

Decoder::ReadResult Decoder::readFrameImpl(std::optional<double> deadline, uint8_t** vbuf,
	std::shared_ptr<upload::Buffer>* destination)
{
	if (!vbuf)
		return ReadResult::Error;
	*vbuf = nullptr;
	if (!opened || !ffmpegState->sws_pointers[0] || (deadline && !std::isfinite(*deadline)))
		return ReadResult::Error;
	auto result = fillPendingFrame();
#if CC_VIDEO_LINUX_READBACK
	if (result == ReadResult::Error && hasHardwareDecoder() && recoverSoftwareVideo(-1.0, -1))
		result = fillPendingFrame();
#endif
	if (deadline)
	{
		// Comparing the next representable time avoids missing an equal PTS due to rounding.
		const auto limit = std::nextafter(*deadline, std::numeric_limits<double>::infinity());
		if ((result == ReadResult::FrameReady && !(pendingTime <= limit)) ||
			(result == ReadResult::EndOfStream && currentFrame >= 0 && limit < frameTime + frameDuration))
			return ReadResult::NeedInput;
	}
	if (result != ReadResult::FrameReady)
		return result;

	// Only the player's private read can lend a frame to the GPU. Public
	// Decoder reads still return the ordinary mutable CPU image.
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
	if (destination && swsFormat == AV_PIX_FMT_RGBA)
	{
		if (!ffmpegState->uploads)
		{
			const auto bytes = static_cast<size_t>(ffmpegState->sws_linesizes[0]) *
				static_cast<size_t>(targetSize.height) + AV_INPUT_BUFFER_PADDING_SIZE;
			ffmpegState->uploads = upload::create(bytes, 1);
		}
		std::shared_ptr<upload::Buffer> next;
		auto write = upload::acquire(ffmpegState->uploads, next);
		if (write.pixels)
		{
			uint8_t* data[] = {write.pixels, nullptr, nullptr, nullptr};
			const auto converted = convertPendingFrame(data, ffmpegState->sws_linesizes);
			if (converted == ReadResult::FrameReady)
			{
				*destination = std::move(next);
				*vbuf = write.pixels;
			}
			return converted;
		}
		destination->reset();
	}
#endif
	const auto converted = convertPendingFrame(ffmpegState->sws_pointers, ffmpegState->sws_linesizes);
	if (converted == ReadResult::FrameReady)
		*vbuf = ffmpegState->sws_pointers[0];
	return converted;
}

uint32_t Decoder::read(uint8_t** vbuf)
{
	return readFrame(vbuf) == ReadResult::FrameReady ? 1 : 0;
}

AVPixelFormat Decoder::getReadFormat()
{
	return swsFormat;
}

bool Decoder::seekTime(double seconds, double& actualSeconds)
{
	if (!opened || !ffmpegState->demuxer->isSeekable() || !std::isfinite(seconds) || seconds < 0)
		return false;

	const bool primeFirstFrame = initialPosition && seconds == 0;
	if (!primeFirstFrame)
	{
		if (ffmpegState->startTimestamp == AV_NOPTS_VALUE && initialPosition)
			fillPendingFrame();
		const auto origin = ffmpegState->startTimestamp == AV_NOPTS_VALUE ? 0 : ffmpegState->startTimestamp;
		const auto ticks = std::floor(static_cast<long double>(seconds) * timeBaseV.den / timeBaseV.num);
		constexpr long double timestampLimit = 9223372036854775808.0L;
		if (ticks >= timestampLimit)
			return false;
		const auto offset = static_cast<int64_t>(ticks);
		if (origin > INT64_MAX - offset || !ffmpegState->demuxer->seekTimestamp(idxVideo, origin + offset))
			return false;
		resetFrameState();
		++generation;
		initialPosition = false;
	}

	const auto limit = std::nextafter(seconds, -std::numeric_limits<double>::infinity());
	while (fillPendingFrame() == ReadResult::FrameReady)
	{
		// Zero means the first decoded video frame, including preroll with negative PTS.
		if (seconds == 0 || (ffmpegState->pendingFrame->best_effort_timestamp != AV_NOPTS_VALUE && pendingTime >= limit))
		{
			actualSeconds = pendingTime;
			return true;
		}
		ffmpegState->pendingFrame.reset();
	}
	return false;
}

bool Decoder::seek(int64_t frameOffset)
{
	if (frameOffset < 0)
		return false;
	const auto rate = getVideoFrameRate();
	if (frameOffset != 0 && (rate.num <= 0 || rate.den <= 0))
		return false;

	const auto time = frameOffset == 0 ? 0.0 : static_cast<double>(frameOffset) * av_q2d(av_inv_q(rate));
	double actualTime;
	if (!seekTime(time, actualTime))
		return false;
	nextFrame = frameOffset;
	return true;
}

int64_t Decoder::tell() const
{
	return currentFrame;
}

int64_t Decoder::getTotalFrames() const
{
	return getVideoFrameCount();
}

double Decoder::getVideoFrameRateForPlayer()
{
	const auto rate = getVideoFrameRate();
	return rate.num > 0 && rate.den > 0 ? av_q2d(rate) : 60.0;
}

Decoder::Decoder()
	: ffmpegState(std::make_unique<FFmpegState>())
{
}

Decoder::~Decoder()
{
	close();
}

int64_t Decoder::getVideoFrameCount(int index) const
{
	if (index == -1) index = idxVideoAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.videoStreams.size())
		return 0;
	return videoInfo.videoStreams.at(index).numFrames;
}

AVRational Decoder::getVideoFrameRate(int index) const
{
	if (index == -1) index = idxVideoAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.videoStreams.size())
		return av_make_q(0, 0);
	return videoInfo.videoStreams.at(index).frameRate;
}

AVRational Decoder::getVideoTimeBase(int index) const
{
	if (index == -1) index = idxVideoAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.videoStreams.size())
		return av_make_q(0, 0);
	return videoInfo.videoStreams.at(index).timeBase;
}

int64_t Decoder::getVideoBitRate(int index) const {
	if (index == -1) index = idxVideoAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.videoStreams.size())
		return 0;
	return videoInfo.videoStreams.at(index).bitRate;
}

AVPixelFormat Decoder::getVideoFormat(int index) const
{
	if (index == -1) index = idxVideoAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.videoStreams.size())
		return AV_PIX_FMT_NONE;
	return videoInfo.videoStreams.at(index).format;
}

std::string Decoder::getVideoFormatName(int index) const
{
	if (index == -1) index = idxVideoAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.videoStreams.size())
		return "";
	const auto ret = videoInfo.videoStreams.at(index).formatName;
	return ret ? ret : "";
}

Size Decoder::getVideoSize(int index) const
{
	if (index == -1) index = idxVideoAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.videoStreams.size())
		return { 0,0 };
	auto& v = videoInfo.videoStreams.at(index);
	return { (float)v.width,(float)v.height };
}

int64_t Decoder::getAudioFrameCount(int index) const
{
	if (index == -1) index = idxAudioAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.audioStreams.size())
		return 0;
	return videoInfo.audioStreams.at(index).numFrames;
}

AVRational Decoder::getAudioTimeBase(int index) const
{
	if (index == -1) index = idxAudioAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.audioStreams.size())
		return av_make_q(0, 0);
	return videoInfo.audioStreams.at(index).timeBase;
}

int64_t Decoder::getAudioBitRate(int index) const
{
	if (index == -1) index = idxAudioAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.audioStreams.size())
		return 0;
	return videoInfo.audioStreams.at(index).bitRate;
}

int Decoder::getAudioSampleRate(int index) const
{
	if (index == -1) index = idxAudioAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.audioStreams.size())
		return 0;
	return videoInfo.audioStreams.at(index).sampleRate;
}

int Decoder::getAudioChannelCount(int index) const
{
	if (index == -1) index = idxAudioAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.audioStreams.size())
		return 0;
	return videoInfo.audioStreams.at(index).channels;
}

std::string Decoder::getAudioChannelLayoutName(int index) const
{
	if (index == -1) index = idxAudioAtInfo;
	if (index < 0 || static_cast<size_t>(index) >= videoInfo.audioStreams.size())
		return "";
	auto& info = videoInfo.audioStreams.at(index);
	const auto ret = info.channelLayoutName;
	if (ret[sizeof(info.channelLayoutName) - 1] != 0) {
		return { ret, sizeof(info.channelLayoutName) };
	}
	return ret;
}

double Decoder::getContainerDuration() const
{
	return videoInfo.duration;
}

double Decoder::getContainerStartTime() const
{
	return videoInfo.start;
}

int64_t Decoder::getContainerBitRate() const
{
	return videoInfo.bitRate;
}

size_t Decoder::getVideoStreamCount() const
{
	return videoInfo.videoStreams.size();
}

size_t Decoder::getAudioStreamCount() const
{
	return videoInfo.audioStreams.size();
}

std::string Decoder::getVideoDecoderName() const
{
	return ffmpegState->pCodecV && ffmpegState->pCodecV->name ? ffmpegState->pCodecV->name : "";
}

AVPixelFormat Decoder::getVideoDecoderHardwareFormat() const
{
	const auto decoder = ffmpegState->demuxer ? static_cast<ffmpeg::VideoDecoder*>(ffmpegState->demuxer->getDecoder(idxVideo)) : nullptr;
	return decoder ? decoder->getHardwareFormat() : AV_PIX_FMT_NONE;
}

AVPixelFormat Decoder::getVideoDecoderSoftwareFormat() const
{
	const auto decoder = ffmpegState->demuxer ? static_cast<ffmpeg::VideoDecoder*>(ffmpegState->demuxer->getDecoder(idxVideo)) : nullptr;
	return decoder ? decoder->getSoftwareFormat() : AV_PIX_FMT_NONE;
}

bool Decoder::isVideoDecoderHardware() const
{
#if defined(_WIN32) || CC_VIDEO_LINUX_READBACK
	return opened && !readError && ffmpegState->deliveredHardware;
#else
	const auto decoder = ffmpegState->demuxer ? static_cast<ffmpeg::VideoDecoder*>(ffmpegState->demuxer->getDecoder(idxVideo)) : nullptr;
	return decoder ? decoder->isHardware() : false;
#endif
}

std::string Decoder::getAudioDecoderName() const
{
	const auto decoder = ffmpegState->demuxer ? ffmpegState->demuxer->getDecoder(idxAudio) : nullptr;
	if (!decoder)
		return "";
	const auto ret = decoder->getCodec()->name;
	return ret ? ret : "";
}

std::string Decoder::getPixelFormatName(AVPixelFormat format)
{
	const auto desc = av_pix_fmt_desc_get(format);
	if (!desc)
		return "";
	return desc->name;
}

std::vector<std::string> Decoder::getAllDecoderNames()
{
	std::vector<std::string> ret;
	for (auto&& c : ffmpeg::Codec::getAllDecoders())
		ret.emplace_back(c->name);
	return ret;
}

std::string Decoder::queryDecoderLongName(const std::string& name)
{
	const auto codec = avcodec_find_decoder_by_name(name.c_str());
	if (!codec)
		return "";
	return codec->long_name ? codec->long_name : "";
}

std::string Decoder::queryDecoderType(const std::string& name)
{
	const auto codec = avcodec_find_decoder_by_name(name.c_str());
	if (!codec)
		return "";
	const auto ret = av_get_media_type_string(codec->type);
	return ret ? ret : "";
}

std::string Decoder::queryDecoderID(const std::string& name)
{
	const auto codec = avcodec_find_decoder_by_name(name.c_str());
	if (!codec)
		return "";
	return avcodec_get_name(codec->id);
}

bool Decoder::queryDecoderSupportsHardware(const std::string& name)
{
	const auto codec = avcodec_find_decoder_by_name(name.c_str());
	if (!codec)
		return false;
	return avcodec_get_hw_config(codec, 0);
}
