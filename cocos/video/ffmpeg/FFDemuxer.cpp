#include "video/NativeFrame.h"
#include "FFDemuxer.h"
#include "FFPointer.h"
#include "FFAvio.h"
#include <new>

using namespace std;
using namespace ffmpeg;

std::vector<const AVInputFormat*> Demuxer::getInputFormats()
{
	std::vector<const AVInputFormat*> ret;
	void* opaque = nullptr;
	auto inputFormat = av_demuxer_iterate(&opaque);
	while (inputFormat)
	{
		ret.push_back(inputFormat);
		inputFormat = av_demuxer_iterate(&opaque);
	}
	return ret;
}

Demuxer::Demuxer() = default;

Demuxer::~Demuxer()
{
	clean();
}

bool Demuxer::init(cc::io::StreamPtr source, const char* name, const std::atomic<bool>* stop)
{
	input = AvioInput::create(std::move(source), stop);
	if (!input)
	{
		VERRO("Could not initialize input stream");
		return false;
	}
	containerContext = avformat_alloc_context();
	if (!containerContext)
		return false;
	containerContext->pb = input->get();
	containerContext->flags |= AVFMT_FLAG_CUSTOM_IO;
	if (stop)
	{
		containerContext->interrupt_callback.callback = [](void* opaque) {
			return static_cast<AvioInput*>(opaque)->isCancelled() ? 1 : 0;
		};
		containerContext->interrupt_callback.opaque = input.get();
	}
	// A supplied stream is the only input. Deny secondary files and URLs.
	containerContext->io_open = [](AVFormatContext*, AVIOContext**, const char*, int, AVDictionary**) {
		return AVERROR(ENOSYS);
	};

	const auto label = name ? name : "video stream";
	int ret;
	if ((ret = avformat_open_input(&containerContext, name, nullptr, nullptr)) < 0)
	{
		VERRO("Failed to open %s: %d", label, input->readError() ? input->readError() : ret);
		return false;
	}
	if ((ret = avformat_find_stream_info(containerContext, nullptr)) < 0)
	{
		VERRO("Failed to read streams from %s: %d", label, input->readError() ? input->readError() : ret);
		return false;
	}

	return true;
}

cc::IntrusivePtr<Demuxer> Demuxer::create(cc::io::StreamPtr source, const char* name, const std::atomic<bool>* stop)
{
	cc::IntrusivePtr ret{new (std::nothrow) Demuxer()};
	if (ret && ret->init(std::move(source), name, stop))
		return ret;
	return nullptr;
}

bool Demuxer::setAudioReceiver(FrameReceiver* receiver, int streamIndex)
{
	if (!receiver || receiver->getMediaType() != AVMEDIA_TYPE_AUDIO)
	{
		VERRO("invalid receiver");
		return false;
	}
	return setReceiver(receiver, AVMEDIA_TYPE_AUDIO, streamIndex);
}

bool Demuxer::setVideoReceiver(FrameReceiver* receiver, int streamIndex)
{
	if (!receiver || receiver->getMediaType() != AVMEDIA_TYPE_VIDEO)
	{
		VERRO("invalid receiver");
		return false;
	}
	return setReceiver(receiver, AVMEDIA_TYPE_VIDEO, streamIndex);
}

bool Demuxer::switchToSoftwareVideo(int streamIndex)
{
	auto previous = getInputStream(streamIndex);
	if (!previous || !isSeekable() || isCancelled() || input->readError())
		return false;
#if CC_VIDEO_LINUX_READBACK
	if (!previous->getDecoder()->getCodecContext()->hw_device_ctx)
#else
	if (!nativeOutput)
#endif
		return false;
	auto stream = previous->getStream();
	auto receiver = previous->getFrameReceiver();
	const auto* codec = softwareVideoCodec(stream->codecpar->codec_id);
	if (!receiver || !codec)
		return false;

	auto decoder = VideoDecoder::createByName(codec->name);
	if (!decoder)
		return false;
	// Bound frame threading while catching up from the preceding keyframe.
	decoder->getCodecContext()->thread_count = 6;
	auto replacement = VideoInputStream::create(decoder, containerContext, stream, false);
	if (!replacement)
		return false;

	// Release queued codec buffers before the codec, then the native output owner.
	receiver->clear();
	replacement->setFrameReceiver(receiver);
	inputStreams.insert(streamIndex, replacement);
	nativeOutput.reset();
	return true;
}

Demuxer::StepResult Demuxer::drain()
{
	for (auto& it : inputStreams)
	{
		switch (it.second->drain(nativeOutput != nullptr))
		{
		case InputStream::DrainResult::Progress:
			return StepResult::Progress;
		case InputStream::DrainResult::Error:
			return state = StepResult::Error;
		case InputStream::DrainResult::Done:
			break;
		}
	}
	return state = StepResult::EndOfStream;
}

Demuxer::StepResult Demuxer::step()
{
	if (state != StepResult::Progress)
		return state;
	if (inputEnded)
		return drain();

	auto packet = newPacketPtr();
	if (!packet)
	{
		VERRO("failed to allocate packet");
		return state = StepResult::Error;
	}

	const auto ret = av_read_frame(containerContext, packet.get());
	if (const auto error = input->readError(); ret < 0 && error)
	{
		VERRO("failed to read video input: %d", error);
		return state = StepResult::Error;
	}
	if (ret == AVERROR_EOF)
	{
		inputEnded = true;
		return drain();
	}
	if (ret == AVERROR(EAGAIN))
		return StepResult::NeedInput;
	if (ret < 0)
	{
		VERRO("failed to read packet: %d", ret);
		return state = StepResult::Error;
	}

	const auto stream = getInputStream(packet->stream_index);
	if (stream && !stream->decodePacket(packet.get()))
		return state = StepResult::Error;
	return StepResult::Progress;
}

bool Demuxer::seekTimestamp(int streamIndex, int64_t timestamp)
{
	if (!isSeekable())
		return false;
	// Bound the seek to a keyframe at or before the requested stream timestamp.
	auto ret = avformat_seek_file(containerContext,
		streamIndex, INT64_MIN, timestamp, timestamp, 0);
	if (ret < 0)
		ret = av_seek_frame(containerContext, streamIndex, timestamp, AVSEEK_FLAG_BACKWARD);
	if (ret < 0)
	{
		VERRO("failed to seek input: %d", ret);
		return false;
	}

	for (auto& it : inputStreams)
		it.second->onSeek();
	inputEnded = false;
	state = StepResult::Progress;
	return true;
}

bool Demuxer::isSeekable() const
{
	return (input->get()->seekable & AVIO_SEEKABLE_NORMAL) != 0;
}

bool Demuxer::isCancelled() const
{
	return input->isCancelled();
}

int Demuxer::getBestAudioStream()
{
	if (bestAudioStream < 0)
	{
		const auto ret = av_find_best_stream(
			containerContext, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
		if (ret < 0)
			return -1;
		bestAudioStream = ret;
	}
	return bestAudioStream;
}

int Demuxer::getBestVideoStream()
{
	if (bestVideoStream < 0)
	{
		const auto ret = av_find_best_stream(
			containerContext, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
		if (ret < 0)
			return -1;
		bestVideoStream = ret;
	}
	return bestVideoStream;
}

ContainerInfo Demuxer::getInfo()
{
	ContainerInfo info{};
	if (containerContext->duration != AV_NOPTS_VALUE)
		info.duration = static_cast<double>(containerContext->duration) / AV_TIME_BASE;
	if (containerContext->start_time != AV_NOPTS_VALUE)
		info.start = static_cast<double>(containerContext->start_time) / AV_TIME_BASE;
	info.bitRate = containerContext->bit_rate;
	info.format = containerContext->iformat;

	for (auto& it : inputStreams)
	{
		it.second->addToContainerInfo(&info);
	}
	return info;
}

FrameReceiver* Demuxer::getFrameReceiver(int streamIndex)
{
	const auto s = inputStreams.at(streamIndex);
	if(s)
		return s->getFrameReceiver();
	return nullptr;
}

Decoder* Demuxer::getDecoder(int streamIndex)
{
	const auto stream = getInputStream(streamIndex);
	return stream ? stream->getDecoder() : nullptr;
}

bool Demuxer::setReceiver(FrameReceiver* receiver, AVMediaType type, int streamIndex)
{
	if (streamIndex < 0)
	{
		int ret = av_find_best_stream(containerContext, type, -1, -1, nullptr, 0);
		if (ret < 0)
		{
			VERRO("can't find stream in input: %d", ret);
			return false;
		}
		streamIndex = ret;
	}
	if (streamIndex >= containerContext->nb_streams ||
		containerContext->streams[streamIndex]->codecpar->codec_type != type)
	{
		VERRO("invalid stream index");
		return false;
	}
	auto inputStream = getOrCreateInputStream(streamIndex);
	if (!inputStream)
	{
		VERRO("failed to create input stream");
		return false;
	}
	inputStream->setFrameReceiver(receiver);
	return true;
}

InputStream* Demuxer::getOrCreateInputStream(int streamIndex)
{
	if (const auto input = getInputStream(streamIndex))
		return input;

	const auto stream = containerContext->streams[streamIndex];
	const auto codecID = stream->codecpar->codec_id;
	cc::IntrusivePtr<InputStream> input;
	switch (stream->codecpar->codec_type)
	{
	case AVMEDIA_TYPE_VIDEO:
	{
		const bool hardware = Vp9Alpha::allowHardware(*stream);
#if CC_VIDEO_NATIVE_OUTPUT
		if (const auto* name = hardware && nativeOutput ? video::native::decoderName(*stream->codecpar) : nullptr)
		{
#if defined(_WIN32)
			nativeOutput->vp9Alpha = Vp9Alpha::tagged(*stream);
#endif
			auto decoder = VideoDecoder::createByName(name);
			if (decoder && video::native::configure(*nativeOutput, decoder->getCodecContext(), *stream->codecpar))
			{
				// Native output needs no software format or transfer context.
				input = VideoInputStream::create(decoder, containerContext, stream, false);
				if (input)
					break;
			}
		}
		nativeOutput.reset();
#endif
		// A CPU destination cannot consume a VideoToolbox mask. Decode
		// both pictures in software for synchronous reads and native fallback.
		if (!hardware || !allowHardware || (CC_VIDEO_VT && Vp9Alpha::tagged(*stream)))
		{
			if (const auto* codec = softwareVideoCodec(codecID))
				if (auto decoder = VideoDecoder::createByName(codec->name))
					input = VideoInputStream::create(decoder, containerContext, stream, false);
			break;
		}
		if (auto decoder = VideoDecoder::createById(codecID))
		{
			input = VideoInputStream::create(decoder, containerContext, stream, true);
			if (!input)
			{
				// Start software fallback with a fresh context and stream parameters.
#if CC_VIDEO_LINUX_READBACK && defined(CC_VIDEO_DAV1D)
				const auto* codec = softwareVideoCodec(codecID);
				if (auto software = codec ? VideoDecoder::createByName(codec->name) : nullptr)
#else
				if (auto software = VideoDecoder::createById(codecID))
#endif
				{
					input = VideoInputStream::create(software, containerContext, stream, false);
				}
			}
		}
		break;
	}
	case AVMEDIA_TYPE_AUDIO:
		if (auto decoder = AudioDecoder::createById(codecID))
		{
			input = AudioInputStream::create(decoder, containerContext, stream);
		}
		break;
	default:
		break;
	}
	if (input)
	{
		inputStreams.insert(streamIndex, input);
	}
	return input.get(); // inputStreams retains the returned borrow.
}

void Demuxer::clean()
{
	inputStreams.clear();
	avformat_close_input(&containerContext);
	input.reset();
}
