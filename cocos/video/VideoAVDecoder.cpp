#include <cerrno>
// Stream.h reaches CCConsole/yasio on Windows, which replaces C errno macros
// with socket error values. Capture FFmpeg's native C errno before that include.
namespace { constexpr int codecAgain = EAGAIN; constexpr int ioNotImplemented = ENOSYS; }

#include "VideoAVDecoder.h"
#include "NativeFrame.h"
#include <thread>
#include <future>
#include "VideoCommon.h"
#include "VideoColor.h"
#include "ffmpeg/FFAvio.h"
#include "ffmpeg/FFPointer.h"
#include "ffmpeg/FFDecoderIO.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <deque>
#include <limits>
#include <string>

using namespace video;

namespace
{
	constexpr size_t packetBudget = 16 * 1024 * 1024;
	constexpr size_t packetLimit = 512;
	constexpr size_t rawBudget = 8 * 1024 * 1024;
	constexpr size_t videoBudget = 64 * 1024 * 1024;
	constexpr int outputRate = 48000;
	constexpr int chunkFrames = 960;
	constexpr AVRational sampleBase{1, outputRate};
	constexpr AVRational microBase{1, AV_TIME_BASE};

	int64_t timestamp(const AVFrame* frame)
	{
		return frame->best_effort_timestamp != AV_NOPTS_VALUE ? frame->best_effort_timestamp : frame->pts;
	}

	bool validTimeBase(AVRational value) { return value.num > 0 && value.den > 0; }

	bool checkedSubtract(int64_t a, int64_t b, int64_t& result)
	{
		if (b > 0 && a < std::numeric_limits<int64_t>::min() + b ||
			b < 0 && a > std::numeric_limits<int64_t>::max() + b)
			return false;
		result = a - b;
		return true;
	}

	bool checkedAdd(int64_t a, int64_t b, int64_t& result)
	{
		if (b > 0 && a > std::numeric_limits<int64_t>::max() - b ||
			b < 0 && a < std::numeric_limits<int64_t>::min() - b)
			return false;
		result = a + b;
		return true;
	}

	bool rescaleTimestamp(int64_t value, AVRational from, AVRational to, int64_t& result)
	{
		result = av_rescale_q(value, from, to);
		// av_rescale reports overflow with INT64_MIN. Neither limit is a usable
		// media timestamp, and rejecting both leaves safe room for arithmetic.
		return result != std::numeric_limits<int64_t>::min() && result != std::numeric_limits<int64_t>::max();
	}
}

struct VideoAVDecoder::Impl
{
	struct Packet
	{
		ffmpeg::packet_ptr packet;
		size_t bytes;
	};
	struct Track
	{
		ffmpeg::DecoderIO io;
		AVCodecContext* codec = nullptr;
		AVStream* stream = nullptr;
		std::deque<Packet> packets;
		ffmpeg::frame_ptr frame = ffmpeg::newFramePtr();
		bool ready = false, draining = false, ended = false, seen = false;
	};

	~Impl()
	{
		swr_free(&swr);
		av_channel_layout_uninit(&inputLayout);
		if (video.frame)
			av_frame_unref(video.frame.get());
		avcodec_free_context(&video.codec);
		avcodec_free_context(&audio.codec);
		avformat_close_input(&format);
	}

	bool fail(AsyncVideoError value, const char* where, const char* message, int code = 0)
	{
		if (error == AsyncVideoError::None)
		{
			error = value;
			stage = where;
			detail = message;
			backend = code;
			VERRO("%s: %s (%d)", where, message, code);
		}
		return false;
	}

	bool mediaTimestamp(int64_t value, AVRational base, int64_t& result)
	{
		int64_t absolute;
		return rescaleTimestamp(value, base, microBase, absolute) && checkedSubtract(absolute, origin, result) ||
			fail(AsyncVideoError::Timestamp, "timestamp", "Media timestamp exceeds signed 64-bit timeline range");
	}

#if CC_VIDEO_NATIVE_OUTPUT
	bool openNativeVideo(int requestedDepth)
	{
		const auto* parameters = video.stream->codecpar;
		if (!stop || !video.frame)
			return false;
		auto reader = native::makeReader(requestedDepth);
		const auto* name = reader ? native::decoderName(*parameters) : nullptr;
		const auto* codec = name ? avcodec_find_decoder_by_name(name) : nullptr;
		if (!codec)
			return false;
		auto* candidate = avcodec_alloc_context3(codec);
		if (!candidate)
			return false;
		candidate->pkt_timebase = video.stream->time_base;
		video.io.configure(*candidate, *video.stream);
#if defined(_WIN32)
		reader->vp9Alpha = ffmpeg::Vp9Alpha::tagged(*video.stream);
#endif
		if (avcodec_parameters_to_context(candidate, parameters) < 0 ||
			!native::configure(*reader, candidate, *parameters) || avcodec_open2(candidate, codec, nullptr) < 0)
		{
			avcodec_free_context(&candidate);
			return false;
		}
		video.codec = candidate;
		nativeOutput = std::move(reader);
		VINFO("FFmpeg %s, stream %d decoder %s", av_version_info(), video.stream->index, codec->name);
		return true;
	}

	bool pollImage()
	{
		const auto result = native::tryAcquire(nativeOutput, *video.frame, video.stream->time_base, *stop, image);
		waiting = result == native::Acquire::Waiting;
		if (result != native::Acquire::Failed)
			return true;
		image.reset();
		acquireFailed = true;
#if defined(__APPLE__) && defined(CC_USE_METAL) && CC_ENABLE_VIDEO_TEXTURE
		return fail(AsyncVideoError::Decode, "VideoToolbox", "Unsupported VT output");
#elif defined(_WIN32)
		return fail(AsyncVideoError::Decode, "D3D11VA", "Invalid hardware video frame");
#else
		return fail(AsyncVideoError::Decode, "AHardwareBuffer", "Could not acquire the matching Surface frame");
#endif
	}
#endif

	bool hasHardwareDecoder() const
	{
#if CC_VIDEO_LINUX_READBACK
		return video.codec && video.codec->hw_device_ctx;
#else
		return nativeOutput != nullptr;
#endif
	}

	bool openTrack(Track& track, int index, AsyncVideoError failure, const PlaybackOptions* options = nullptr)
	{
		track.stream = format->streams[index];
		if (!validTimeBase(track.stream->time_base))
			return fail(failure, "codec", "Invalid stream time base");
#if CC_VIDEO_NATIVE_OUTPUT
		if (options && options->decodePolicy == DecodePolicy::Auto && &track == &video &&
			ffmpeg::Vp9Alpha::allowHardware(*track.stream) &&
			openNativeVideo(options->hardwareQueueDepth))
			return true;
#elif CC_VIDEO_LINUX_READBACK
		if (options && options->decodePolicy == DecodePolicy::Auto && &track == &video && track.frame &&
			ffmpeg::Vp9Alpha::allowHardware(*track.stream))
		{
			track.codec = ffmpeg::VideoDecoder::openHardwareContext(*track.stream, track.io);
			if (track.codec)
				return true;
		}
#endif
		const auto id = track.stream->codecpar->codec_id;
		const auto* codec = &track == &video ? ffmpeg::softwareVideoCodec(id) : avcodec_find_decoder(id);
		if (!codec || !(track.codec = avcodec_alloc_context3(codec)) || !track.frame)
			return fail(failure, "codec", "Selected stream has no available decoder");
		int result = avcodec_parameters_to_context(track.codec, track.stream->codecpar);
		if (result >= 0)
		{
			track.codec->pkt_timebase = track.stream->time_base;
			track.io.configure(*track.codec, *track.stream);
			result = track.io.open(track.codec, codec, *track.stream);
		}
		if (result < 0)
			return fail(failure, "codec", "Could not open selected decoder", result);
		VINFO("FFmpeg %s, stream %d decoder %s", av_version_info(), index, codec->name);
		return true;
	}

	int probe(AVFormatContext*& context)
	{
		context = avformat_alloc_context();
		if (!context)
			return AVERROR(ENOMEM);
		context->pb = input->get();
		context->flags |= AVFMT_FLAG_CUSTOM_IO;
		context->interrupt_callback.callback = [](void* opaque) {
			return static_cast<ffmpeg::AvioInput*>(opaque)->isCancelled() ? 1 : 0;
		};
		context->interrupt_callback.opaque = input.get();
		context->io_open = [](AVFormatContext*, AVIOContext**, const char*, int, AVDictionary**) {
			return AVERROR(ioNotImplemented);
		};
		const int result = avformat_open_input(&context, nullptr, nullptr, nullptr);
		return result < 0 ? result : avformat_find_stream_info(context, nullptr);
	}

	bool open(cc::io::StreamPtr source, const std::atomic<bool>* cancellation, const PlaybackOptions& options)
	{
		stop = cancellation;
		input = ffmpeg::AvioInput::create(std::move(source), stop);
		if (!input)
			return fail(AsyncVideoError::Open, "open", "Could not allocate media input");
		const int result = probe(format);
		if (result < 0)
			return fail(AsyncVideoError::Open, "probe", "Could not probe media", result);
		const auto vi = av_find_best_stream(format, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
		if (vi < 0 || !openTrack(video, vi, AsyncVideoError::Decode, &options))
			return fail(AsyncVideoError::Open, "video", "No playable video stream", vi);
		for (unsigned int i = 0; i < format->nb_streams; ++i)
			if (format->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO)
				++metadata.audioTracks;
		if (metadata.audioTracks)
		{
			metadata.audioStream = av_find_best_stream(format, AVMEDIA_TYPE_AUDIO, -1, vi, nullptr, 0);
			if (metadata.audioStream < 0 || !openTrack(audio, metadata.audioStream, AsyncVideoError::AudioDecode))
				return fail(AsyncVideoError::AudioDecode, "audio", "No playable recommended audio stream", metadata.audioStream);
		}
		else
			audio.ended = true;
		metadata.width = video.codec->width;
		metadata.height = video.codec->height;
#if CC_VIDEO_VT
		metadata.vp9Alpha = ffmpeg::Vp9Alpha::tagged(*video.stream);
#endif
#if CC_VIDEO_DMABUF
		if (native::canShare(*video.codec))
			sharedSlots = nativeQueueDepth(metadata.width, metadata.height, options.hardwareQueueDepth);
#endif
		const auto rate = av_guess_frame_rate(format, video.stream, nullptr);
		metadata.frameRate = validTimeBase(rate) ? av_q2d(rate) : 0.0;
		if (format->duration > 0 && format->duration != AV_NOPTS_VALUE)
			metadata.duration = static_cast<double>(format->duration) / AV_TIME_BASE;
		if (format->start_time == std::numeric_limits<int64_t>::max())
			return fail(AsyncVideoError::Timestamp, "origin", "Container origin is outside the supported timestamp range");
		if (format->start_time != AV_NOPTS_VALUE)
			origin = format->start_time;
		else
		{
			for (const auto* track : {&video, &audio})
				if (track->stream && track->stream->start_time != AV_NOPTS_VALUE)
				{
					int64_t value;
					if (!rescaleTimestamp(track->stream->start_time, track->stream->time_base, microBase, value))
						return fail(AsyncVideoError::Timestamp, "origin", "Stream origin timestamp overflow");
					origin = origin == AV_NOPTS_VALUE ? value : std::min(origin, value);
				}
		}
		// With no metadata origin, retain the first actual output from both selected
		// tracks. An unseen track is never mistaken for a timestamp-less track.
		while (origin == AV_NOPTS_VALUE && (!video.seen && !video.ended || audio.codec && !audio.seen && !audio.ended))
		{
			if (stop && stop->load())
				return false;
			bool progress = false;
			if (!decode(video, !video.ready, progress, AsyncVideoError::Decode) ||
				!decode(audio, !audio.ready, progress, AsyncVideoError::AudioDecode))
				return false;
			if ((!video.seen && !video.ended) || (audio.codec && !audio.seen && !audio.ended))
				if (!readPacket(progress))
					return false;
			if (budgetBlocked)
				return fail(AsyncVideoError::BufferBudget, "origin probe", "Packet budget exhausted before both selected tracks produced their first decoded output");
		}
		if (origin == AV_NOPTS_VALUE)
		{
			for (const auto* track : {&video, &audio})
				if (track->ready && timestamp(track->frame.get()) != AV_NOPTS_VALUE)
				{
					int64_t value;
					if (!rescaleTimestamp(timestamp(track->frame.get()), track->stream->time_base, microBase, value))
						return fail(AsyncVideoError::Timestamp, "origin", "Decoded origin timestamp overflow");
					origin = origin == AV_NOPTS_VALUE ? value : std::min(origin, value);
				}
			if (origin == AV_NOPTS_VALUE)
			{
				origin = 0;
				estimated = true;
				VWARN("No usable media origin; estimating timestamp origin at zero");
			}
		}
		return true;
	}

	// Retain only compressed video that the hardware decoder accepted. A key
	// packet may precede the last B pictures of the preceding GOP in decode
	// order. Keep that GOP until we know which picture actually failed.
	void remember(Packet&& packet)
	{
		historyBytes += packet.bytes;
		history.emplace_back(std::move(packet));
		while (!history.empty() && (historyBytes > packetBudget ||
			history.size() > packetLimit || !(history.front().packet->flags & AV_PKT_FLAG_KEY)))
			popHistory();
	}

	void popHistory()
	{
		historyBytes -= history.front().bytes;
		history.pop_front();
	}

	// A queued picture may fail import later. Advance the history floor
	// only when the owner has actually selected a picture for display.
	void discardOldHistory(int64_t floor)
	{
		for (size_t i = history.size(); i > 1; --i)
		{
			const auto* packet = history[i - 1].packet.get();
			int64_t absolute, pts;
			if ((packet->flags & AV_PKT_FLAG_KEY) && packet->pts != AV_NOPTS_VALUE &&
				rescaleTimestamp(packet->pts, video.stream->time_base, microBase, absolute) &&
				checkedSubtract(absolute, origin, pts) && pts <= floor)
			{
				while (--i)
					popHistory();
				break;
			}
		}
	}

	bool fallbackToSoftware(double failedSeconds)
	{
		if (!hasHardwareDecoder() || (stop && *stop))
			return false;
		// Preserve the demux cursor, unsubmitted packets, audio queue, clock,
		// resampler and common origin. Rewind only video to a decodable keyframe.
		int64_t resume = target;
		if (consumedVideo != AV_NOPTS_VALUE && !checkedAdd(consumedVideo, 1, resume))
			return false;
		if (videoPrepared && videoTime >= resume)
			resume = videoTime;
		if (failedSeconds >= 0)
			resume = std::max(target, static_cast<int64_t>(std::llround(failedSeconds * AV_TIME_BASE)));
		const auto* codec = ffmpeg::softwareVideoCodec(video.stream->codecpar->codec_id);
		auto* software = codec ? avcodec_alloc_context3(codec) : nullptr;
		if (!software)
			return false;
		const auto* parameters = video.stream->codecpar;
		int status = avcodec_parameters_to_context(software, parameters);
		software->pkt_timebase = video.stream->time_base;
		software->thread_count = 6;
		video.io.configure(*software, *video.stream);
		if (status >= 0)
			status = video.io.open(software, codec, *video.stream);
		if (status < 0)
		{
			avcodec_free_context(&software);
			return false;
		}
		discardOldHistory(resume);
		av_frame_unref(video.frame.get());
		image.reset();
		auto* old = video.codec;
		video.codec = software;
		// Releasing MediaCodec may block for tens of milliseconds. Keep
		// the output owner alive on that thread and join via the future on close.
		try
		{
			retiring = std::async(std::launch::async, [old, owner = nativeOutput]() mutable {
				avcodec_free_context(&old);
				owner.reset();
			});
		}
		catch (...)
		{
			avcodec_free_context(&old);
		}
		nativeOutput.reset();
		seekKey = AV_NOPTS_VALUE;
		waiting = acquireFailed = false;
		video.ready = video.draining = video.ended = videoPrepared = false;
		// A GOP larger than the bounded history cannot be reconstructed.
		// Never feed dependent packets to an unprimed software decoder.
		needKey = history.empty();
		lastVideoTime = AV_NOPTS_VALUE;
		resumeFrom = resume;
		// Recompute the index if recovery had to skip an oversized GOP.
		if (failedSeconds >= 0 || needKey)
			indexAfterSeek = true;
		else if (const auto* key = history.front().packet.get(); key->pts != AV_NOPTS_VALUE)
		{
			int64_t absolute, pts;
			if (rescaleTimestamp(key->pts, video.stream->time_base, microBase, absolute) &&
				checkedSubtract(absolute, origin, pts) && pts > resumeFrom)
				indexAfterSeek = true;
		}
		error = AsyncVideoError::None;
		backend = 0;
		stage.clear();
		detail.clear();
		VWARN("Resuming video with %s at %lld us (%zu compressed packets)",
			codec->name, (long long)resumeFrom, history.size());
		return true;
	}

	bool decode(Track& track, bool allowed, bool& progress, AsyncVideoError failure)
	{
		if (!track.codec || track.ended || track.ready || !allowed)
			return true;
		// Keep one pending surface until presentation timing has been checked.
		int result = track.io.receiveRaw(track.codec, track.frame.get());
		if (result >= 0)
		{
			track.ready = track.seen = true;
			progress = true;
			return true;
		}
		if (result == AVERROR_EOF)
		{
			track.ended = true;
			progress = true;
			return true;
		}
		if (result != AVERROR(codecAgain))
			return fail(failure, "receive", "Decoder receive failed", result);
		const bool replay = &track == &video && !hasHardwareDecoder() && !history.empty();
		if (replay || !track.packets.empty())
		{
			auto& front = replay ? history.front() : track.packets.front();
			if (&track == &video && needKey)
			{
				if (!(front.packet->flags & AV_PKT_FLAG_KEY))
				{
					bytes -= front.bytes;
					--packets;
					track.packets.pop_front();
					indexAfterSeek = progress = true;
					return true;
				}
				needKey = false;
			}
			result = track.io.send(track.codec, front.packet.get());
			if (result >= 0)
			{
				if (replay)
					popHistory();
				else
				{
					bytes -= front.bytes;
					--packets;
					if (hasHardwareDecoder() && &track == &video)
						remember(std::move(front));
					track.packets.pop_front();
				}
				progress = true;
			}
			else if (result != AVERROR(codecAgain))
				return fail(failure, "send", "Decoder send failed", result);
		}
		else if (inputEnded && !track.draining)
		{
			if (&track == &video && needKey)
				return fail(failure, "video recovery", "No keyframe in recovery history or remaining input");
			result = track.io.send(track.codec, nullptr);
			if (result >= 0 || result == AVERROR_EOF)
			{
				track.draining = true;
				progress = true;
			}
			else if (result != AVERROR(codecAgain))
				return fail(failure, "drain", "Decoder drain failed", result);
		}
		return true;
	}

	// The index is only a hint. If it cannot be confirmed within the
	// packet budget, replay the original preroll once. Neither decoder
	// has consumed a packet yet, so the codec state is still clean.
	bool retryPreroll()
	{
		seekKey = AV_NOPTS_VALUE;
		audio.packets.clear();
		bytes = packets = 0;
		inputEnded = false;
		return seekDemuxer(origin + target, audioEnabled);
	}

	bool readPacket(bool& progress)
	{
		if (inputEnded)
			return true;
		if (packets >= packetLimit || bytes >= packetBudget)
		{
			budgetBlocked = true;
			return true;
		}
		auto packet = ffmpeg::newPacketPtr();
		if (!packet)
			return fail(AsyncVideoError::BufferBudget, "demux", "Could not allocate packet");
		const int result = av_read_frame(format, packet.get());
		if (result == AVERROR(codecAgain))
		{
			needInput = true;
			return true;
		}
		if (result == AVERROR_EOF && !input->readError())
		{
			inputEnded = true;
			progress = true;
			return true;
		}
		if (result < 0)
			return fail(AsyncVideoError::Decode, "demux", "Media input failed", input->readError() ? input->readError() : result);
		progress = true;
		Track* track = packet->stream_index == video.stream->index ? &video :
			audio.stream && packet->stream_index == audio.stream->index && audioEnabled ? &audio : nullptr;
		if (!track)
			return true;
		if (packet->size < 0)
			return fail(AsyncVideoError::BufferBudget, "demux", "Invalid compressed packet length");
		size_t cost = static_cast<size_t>(packet->size);
		for (int i = 0; i < packet->side_data_elems; ++i)
		{
			if (packet->side_data[i].size > packetBudget - std::min(cost, packetBudget))
				return fail(AsyncVideoError::BufferBudget, "demux", "Compressed packet side data exceeds budget");
			cost += packet->side_data[i].size;
		}
		if (seekKey != AV_NOPTS_VALUE)
		{
			if (cost > packetBudget - bytes)
				return retryPreroll();
			if (track == &video)
			{
				// Keep all audio preroll. Skip compressed video only up to
				// an actual key packet with the indexed presentation time.
				if (packet->pts != AV_NOPTS_VALUE && packet->pts < seekKey)
				{
					// Never skip an eligible picture (including VFR) or
					// a configuration change needed at the next key.
					int64_t absolute, pts;
					if (!rescaleTimestamp(packet->pts, video.stream->time_base, microBase, absolute) ||
						!checkedSubtract(absolute, origin, pts) || pts >= target ||
						av_packet_get_side_data(packet.get(), AV_PKT_DATA_NEW_EXTRADATA, nullptr))
						return retryPreroll();
					return true;
				}
				if (packet->pts != seekKey || !(packet->flags & AV_PKT_FLAG_KEY) ||
					(packet->flags & (AV_PKT_FLAG_CORRUPT | AV_PKT_FLAG_DISCARD)))
					return retryPreroll();
				seekKey = AV_NOPTS_VALUE;
			}
		}
		if (cost > packetBudget - bytes)
			return fail(AsyncVideoError::BufferBudget, "demux", "Compressed packet exceeds shared packet budget");
		bytes += cost;
		++packets;
		track->packets.push_back({std::move(packet), cost});
		return true;
	}

	bool checkResidentBytes(const AVFrame* frame)
	{
		size_t resident = 0;
		const auto account = [&](const AVBufferRef* buffer) {
			if (!buffer)
				return true;
			if (buffer->size > videoBudget - resident)
				return false;
			resident += buffer->size;
			return true;
		};
		if (const auto* mask = ffmpeg::Vp9Alpha::mask(*frame))
			for (const auto* buffer : mask->buf)
				if (!account(buffer))
					return fail(AsyncVideoError::FrameBudget, "video", "Pending alpha buffers exceed 64 MiB");
		for (const auto* buffer : frame->buf)
			if (!account(buffer))
				return fail(AsyncVideoError::FrameBudget, "video", "Pending raw video buffers exceed 64 MiB");
		for (int i = 0; i < frame->nb_extended_buf; ++i)
			if (!account(frame->extended_buf[i]))
				return fail(AsyncVideoError::FrameBudget, "video", "Pending raw video buffers exceed 64 MiB");
		return true;
	}

	bool validateBuffers(const AVFrame* frame)
	{
		const int rawBytes = av_image_get_buffer_size(static_cast<AVPixelFormat>(frame->format), frame->width, frame->height, 1);
		if (rawBytes <= 0 || static_cast<size_t>(rawBytes) > videoBudget)
			return fail(AsyncVideoError::FrameBudget, "video", "Pending raw video frame exceeds 64 MiB");
		return true;
	}

	bool prepareVideo()
	{
		if (!video.ready || videoPrepared)
			return true;
		const auto* frame = video.frame.get();
		if (frame->width != metadata.width || frame->height != metadata.height)
			return fail(AsyncVideoError::FrameBudget, "video", "Midstream video size changes are unsupported");
		if (nativeOutput)
		{
#if defined(__APPLE__) && defined(CC_USE_METAL) && CC_ENABLE_VIDEO_TEXTURE
			if (frame->format != AV_PIX_FMT_VIDEOTOOLBOX || !frame->data[3] || frame->pts == AV_NOPTS_VALUE)
				return fail(AsyncVideoError::Decode, "VideoToolbox", "Expected a timestamped VT frame");
#elif defined(_WIN32)
			if (frame->format != AV_PIX_FMT_D3D11)
				return fail(AsyncVideoError::Decode, "D3D11VA", "Expected a D3D11 decoder frame");
#else
			if (frame->format != AV_PIX_FMT_MEDIACODEC || !frame->data[3] || frame->pts == AV_NOPTS_VALUE)
				return fail(AsyncVideoError::Decode, "AHardwareBuffer", "Expected a timestamped MediaCodec surface frame");
#endif
		}
		else if (!frame->hw_frames_ctx && !validateBuffers(frame))
			return false;
		if (!checkResidentBytes(frame))
			return false;
		const auto pts = timestamp(frame);
		if (pts == AV_NOPTS_VALUE)
		{
			estimated = true;
			if (target > 0 && lastVideoTime == AV_NOPTS_VALUE)
				return fail(AsyncVideoError::Seek, "video timestamp", "Exact nonzero seek requires video timestamps");
			if (lastVideoTime == AV_NOPTS_VALUE)
				videoTime = streamStart(video);
			else if (!checkedAdd(lastVideoTime, lastVideoDuration, videoTime))
				return fail(AsyncVideoError::Timestamp, "video timestamp", "Estimated video timestamp overflow");
		}
		else if (!mediaTimestamp(pts, video.stream->time_base, videoTime))
			return false;
		if (resumeFrom != AV_NOPTS_VALUE)
		{
			if (pts == AV_NOPTS_VALUE)
				return fail(AsyncVideoError::Timestamp, "video recovery", "Missing pre-roll timestamp");
			if (videoTime < resumeFrom)
			{
				// Software pre-roll rebuilds references only. Never increment
				// videoIndex or present an already consumed picture a second time.
				av_frame_unref(video.frame.get());
				video.ready = false;
				return true;
			}
			resumeFrom = AV_NOPTS_VALUE;
		}
		if (lastVideoTime != AV_NOPTS_VALUE && videoTime < lastVideoTime)
			return fail(AsyncVideoError::Timestamp, "video timestamp", "Video timestamp moved backwards after decoder reorder");
		videoDuration = frame->duration > 0 ? av_rescale_q(frame->duration, video.stream->time_base, microBase) :
			lastVideoDuration > 0 ? lastVideoDuration : metadata.frameRate > 0 ? static_cast<int64_t>(AV_TIME_BASE / metadata.frameRate) : 0;
		int64_t end;
		if (videoDuration < 0 || !checkedAdd(videoTime, videoDuration, end))
			return fail(AsyncVideoError::Timestamp, "video timestamp", "Video frame coverage timestamp overflow");
		lastVideoTime = videoTime;
		lastVideoDuration = videoDuration;
		videoEnd = std::max(videoEnd, end);
		if (indexAfterSeek && videoTime >= target)
		{
			// Preroll is decoded but is not counted twice on top of a target-frame
			// estimate. Establish the estimate once from the actual landing PTS.
			int64_t relative;
			if (!checkedSubtract(videoTime, streamStart(video), relative))
				return fail(AsyncVideoError::Timestamp, "video index", "Landing frame index timestamp overflow");
			const double estimate = relative > 0 && metadata.frameRate > 0 ?
				static_cast<double>(relative) / AV_TIME_BASE * metadata.frameRate : 0.0;
			videoIndex = std::isfinite(estimate) && estimate >= 0.0 &&
				estimate < static_cast<double>(std::numeric_limits<int64_t>::max()) ? std::llround(estimate) : 0;
			indexAfterSeek = false;
		}
		videoPrepared = true;
		return error == AsyncVideoError::None;
	}

	int64_t streamStart(const Track& track)
	{
		int64_t result = 0;
		if (track.stream->start_time != AV_NOPTS_VALUE)
			mediaTimestamp(track.stream->start_time, track.stream->time_base, result);
		return result;
	}

	bool buildResampler(const AVFrame* frame)
	{
		const int channels = frame->ch_layout.nb_channels;
		if (frame->sample_rate < 8000 || frame->sample_rate > 192000 || channels < 1 || channels > 8)
			return fail(AsyncVideoError::AudioDecode, "audio format", "Audio format must have 1-8 channels and 8-192 kHz");
		AVChannelLayout layout{};
		if (frame->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC || !av_channel_layout_check(&frame->ch_layout))
		{
			if (channels > 2)
				return fail(AsyncVideoError::AudioDecode, "audio layout", "Multichannel audio requires an explicit supported channel layout");
			av_channel_layout_default(&layout, channels);
		}
		else if (av_channel_layout_copy(&layout, &frame->ch_layout) < 0)
			return fail(AsyncVideoError::AudioDecode, "audio layout", "Could not copy audio channel layout");
		AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
		const int result = swr_alloc_set_opts2(&swr, &stereo, AV_SAMPLE_FMT_S16, outputRate,
			&layout, static_cast<AVSampleFormat>(frame->format), frame->sample_rate, 0, nullptr);
		// swr_build_matrix2 normalizes/scales SWR_CH_MAX rows and columns,
		// including unused channels (rematrix.c). A compact 2*channels matrix
		// is insufficient; stride must also cover the full 64-column traversal.
		constexpr int matrixStride = 64;
		std::array<double, matrixStride * matrixStride> matrix{};
		int matrixResult = 0;
		if (channels == 1)
		{
			matrix[0] = matrix[matrixStride] = 1.0;
		}
		else if (channels == 2 && av_channel_layout_compare(&layout, &stereo) == 0)
		{
			matrix[0] = matrix[matrixStride + 1] = 1.0;
		}
		else
			matrixResult = swr_build_matrix2(&layout, &stereo, std::sqrt(0.5), std::sqrt(0.5),
				0.0, 1.0, 1.0, matrix.data(), matrixStride, AV_MATRIX_ENCODING_NONE, nullptr);
		if (result < 0 || !swr || matrixResult < 0)
		{
			av_channel_layout_uninit(&layout);
			return fail(AsyncVideoError::AudioDecode, "resample", "Could not construct stereo resampler matrix", result < 0 ? result : matrixResult);
		}
		int configured = swr_set_matrix(swr, matrix.data(), matrixStride);
		if (configured >= 0)
			configured = swr_init(swr);
		if (configured < 0)
		{
			av_channel_layout_uninit(&layout);
			return fail(AsyncVideoError::AudioDecode, "resample", "Could not initialize resampler", configured);
		}
		av_channel_layout_uninit(&inputLayout);
		inputLayout = layout;
		inputRate = frame->sample_rate;
		inputFormat = static_cast<AVSampleFormat>(frame->format);
		return true;
	}

	bool sameAudioFormat(const AVFrame* frame) const
	{
		if (!swr || frame->sample_rate != inputRate || frame->format != inputFormat || frame->ch_layout.nb_channels != inputLayout.nb_channels)
			return false;
		if (frame->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC)
			return inputLayout.nb_channels <= 2;
		return av_channel_layout_compare(&frame->ch_layout, &inputLayout) == 0;
	}

	bool prepareAudio()
	{
		if (!audio.ready || audioPrepared)
			return true;
		const auto* frame = audio.frame.get();
		const int channels = frame->ch_layout.nb_channels;
		const auto bps = av_get_bytes_per_sample(static_cast<AVSampleFormat>(frame->format));
		if (frame->nb_samples < 0 || frame->sample_rate < 8000 || frame->sample_rate > 192000 || channels < 1 || channels > 8 || bps <= 0 ||
			frame->nb_samples > frame->sample_rate || static_cast<uint64_t>(frame->nb_samples) * channels * bps > rawBudget)
			return fail(AsyncVideoError::BufferBudget, "audio frame", "Raw audio frame exceeds one second or 8 MiB budget");
		const auto pts = timestamp(frame);
		int64_t start;
		if (pts == AV_NOPTS_VALUE)
		{
			estimated = true;
			if (target > 0 && expectedAudio == AV_NOPTS_VALUE)
				return fail(AsyncVideoError::Seek, "audio timestamp", "Exact nonzero seek requires audio timestamps");
			start = expectedAudio == AV_NOPTS_VALUE ? av_rescale_q(streamStart(audio), microBase, sampleBase) : expectedAudio;
		}
		else
		{
			int64_t absolute, originSample;
			if (!rescaleTimestamp(pts, audio.stream->time_base, sampleBase, absolute) ||
				!rescaleTimestamp(origin, microBase, sampleBase, originSample) || !checkedSubtract(absolute, originSample, start))
				return fail(AsyncVideoError::Timestamp, "audio timestamp", "Audio timestamp exceeds signed 64-bit sample timeline");
		}
		if (expectedAudio == AV_NOPTS_VALUE)
		{
			// The queue is anchored at the requested time. A known late start
			// can exceed the limit for discontinuities in the middle of a track.
			outputPosition = std::min(start, targetSample);
			if (start > targetSample)
				discontinuity = start - targetSample;
		}
		else
		{
			int64_t difference;
			if (!checkedSubtract(start, expectedAudio, difference) || difference > outputRate || difference < -outputRate)
				return fail(AsyncVideoError::Timestamp, "audio timestamp", "Audio timestamp discontinuity exceeds one second");
			if (difference > 1)
			{
				discontinuity = difference;
				gap += static_cast<uint64_t>(difference);
			}
			else if (difference < -1)
			{
				discontinuity = difference;
				overlap += static_cast<uint64_t>(-difference);
			}
		}
		// Duration is calculated from decoded (already codec-trimmed) samples.
		if (!checkedAdd(start, av_rescale_q(frame->nb_samples, AVRational{1, frame->sample_rate}, sampleBase), expectedAudio))
			return fail(AsyncVideoError::Timestamp, "audio timestamp", "Audio sample endpoint overflow");
		audioOffset = 0;
		audioDiscontinuityHandled = false;
		audioPrepared = true;
		return error == AsyncVideoError::None;
	}

	bool emitConverted(int converted)
	{
		if (converted < 0)
			return fail(AsyncVideoError::AudioDecode, "resample", "Audio conversion failed", converted);
		// Never enqueue samples before the seek target or replay a part of the
		// timeline already delivered. This also trims gaps inside seek preroll.
		const int trim = outputPosition >= deliveredUntil ? 0 :
			outputPosition < deliveredUntil - converted ? converted : static_cast<int>(deliveredUntil - outputPosition);
		if (!checkedAdd(outputPosition, converted, outputPosition))
			return fail(AsyncVideoError::Timestamp, "resample timestamp", "Converted sample endpoint overflow");
		deliveredUntil = std::max(deliveredUntil, outputPosition);
		pcmFrames = converted - trim;
		if (trim && pcmFrames)
			std::move(pcm.begin() + trim * 2, pcm.begin() + converted * 2, pcm.begin());
		return true;
	}

	bool convertAudio(bool& progress)
	{
		if (pcmFrames)
			return true;
		if (!audio.ready)
		{
			if (audio.ended && swr && !resamplerEnded)
			{
				uint8_t* output[] = {reinterpret_cast<uint8_t*>(pcm.data())};
				const int converted = swr_convert(swr, output, chunkFrames, nullptr, 0);
				if (!emitConverted(converted))
					return false;
				resamplerEnded = converted == 0;
				progress = true;
			}
			else if (audio.ended)
				resamplerEnded = true;
			return true;
		}
		if (!prepareAudio())
			return false;
		// Drain an old format before changing it. The new frame remains held.
		if (!audioDiscontinuityHandled && swr && (!sameAudioFormat(audio.frame.get()) || discontinuity))
		{
			uint8_t* output[] = {reinterpret_cast<uint8_t*>(pcm.data())};
			const int converted = swr_convert(swr, output, chunkFrames, nullptr, 0);
			if (!emitConverted(converted))
				return false;
			progress = true;
			if (converted)
				return true;
			swr_free(&swr);
		}
		audioDiscontinuityHandled = true;
		if (discontinuity < 0)
		{
			if (!checkedAdd(outputPosition, discontinuity, outputPosition))
				return fail(AsyncVideoError::Timestamp, "audio overlap", "Overlap sample position overflow");
			discontinuity = 0;
		}
		if (discontinuity > 0)
		{
			const int count = static_cast<int>(std::min<int64_t>(discontinuity, chunkFrames));
			std::fill_n(pcm.begin(), count * 2, int16_t{});
			discontinuity -= count;
			progress = true;
			return emitConverted(count);
		}
		if (!swr && !buildResampler(audio.frame.get()))
			return false;
		const auto* frame = audio.frame.get();
		const int bytesPerSample = av_get_bytes_per_sample(inputFormat);
		const bool planar = av_sample_fmt_is_planar(inputFormat) != 0;
		const int count = std::min(frame->nb_samples - audioOffset,
			std::max(1, static_cast<int>(av_rescale_rnd(chunkFrames, inputRate, outputRate, AV_ROUND_DOWN))));
		std::array<const uint8_t*, 8> pointers{};
		for (int i = 0; i < (planar ? inputLayout.nb_channels : 1); ++i)
			pointers[i] = frame->extended_data[i] + static_cast<ptrdiff_t>(audioOffset) * bytesPerSample * (planar ? 1 : inputLayout.nb_channels);
		const auto delay = swr_get_delay(swr, inputRate);
		if (delay < 0 || delay > inputRate ||
			av_rescale_q(delay + frame->nb_samples, AVRational{1, inputRate}, sampleBase) > outputRate - chunkFrames ||
			static_cast<uint64_t>(delay) * inputLayout.nb_channels * bytesPerSample +
			static_cast<uint64_t>(frame->nb_samples) * inputLayout.nb_channels * bytesPerSample + sizeof(pcm) > rawBudget)
			return fail(AsyncVideoError::BufferBudget, "resample budget", "Audio frame and conversion delay exceed temporary budget");
		uint8_t* output[] = {reinterpret_cast<uint8_t*>(pcm.data())};
		const int converted = swr_convert(swr, output, chunkFrames, pointers.data(), count);
		if (!emitConverted(converted))
			return false;
		audioOffset += count;
		progress = true;
		if (audioOffset == frame->nb_samples)
		{
			av_frame_unref(audio.frame.get());
			audio.ready = audioPrepared = false;
		}
		return true;
	}

	Step step(bool wantVideo, bool wantAudio)
	{
		if (error != AsyncVideoError::None)
			return Step::Error;
		bool progress = false;
		needInput = false;
		budgetBlocked = false;
		// Verify the anchor before submitting either track. One read per
		// step keeps a new seek or close interruptible even on sparse input.
		if (seekKey != AV_NOPTS_VALUE)
		{
			if (!wantVideo || inputEnded || seekReads >= 3 * packetLimit / 4 || bytes >= packetBudget / 2)
				return retryPreroll() ? Step::Progress : Step::Error;
			if (!readPacket(progress))
				return Step::Error;
			if (needInput)
				return Step::NeedInput;
			++seekReads;
			return Step::Progress;
		}
		if (wantAudio && audioEnabled && !convertAudio(progress))
			return Step::Error;
		if (!decode(audio, wantAudio && audioEnabled && !pcmFrames, progress, AsyncVideoError::AudioDecode))
			return Step::Error;
#if defined(__ANDROID__) || CC_VIDEO_LINUX_READBACK
		// A blocking video receive (including Linux readback) can starve the
		// device even when video frames are available. Refill the existing PCM
		// budget first. Bound lookahead for sparse or non-interleaved streams.
		if (wantAudio && audioEnabled
#if defined(__ANDROID__)
			&& !nativeOutput && video.stream->codecpar->codec_id == AV_CODEC_ID_AV1
#endif
			)
		{
			if (!progress && !inputEnded && !audio.ended && !audio.ready && !pcmFrames && audio.packets.empty() &&
				video.packets.size() < 12 && bytes < packetBudget / 2 && !readPacket(progress))
				return Step::Error;
			if (progress)
				return Step::Progress;
		}
#endif
		if (!decode(video, wantVideo, progress, AsyncVideoError::Decode) || !prepareVideo())
			return Step::Error;
		if (video.ready && videoPrepared && videoTime < target)
		{
			consumeVideo();
			progress = true;
		}
#if CC_VIDEO_NATIVE_OUTPUT
		// Pre-roll frames above are simply unreferenced. Once released to the
		// Surface the frame stays pending while audio decoding and output run.
		if (nativeOutput && video.ready && videoPrepared && (!image || waiting))
		{
			if (!pollImage())
				return Step::Error;
			progress = progress || !waiting;
		}
#endif
		// During video pre-roll the video decoder may make progress every
		// iteration. Keep reading for AAC even while it has packets to replay.
		if (progress && resumeFrom != AV_NOPTS_VALUE && !inputEnded && wantAudio &&
			audioEnabled && !audio.ended && !audio.ready && !pcmFrames && audio.packets.empty() &&
			!readPacket(progress))
			return Step::Error;
		if (progress)
			return Step::Progress;
		if (video.ended && (!audioEnabled || audio.ended && resamplerEnded) && !video.ready && !pcmFrames)
			return Step::End;
		// Do not read ahead merely because a caller has stopped consuming outputs.
		// When either track needs supply, the other track may accumulate packets.
		const bool videoNeedsInput = wantVideo && !video.ready && !video.ended;
		const bool audioNeedsInput = wantAudio && audioEnabled && !audio.ready && !pcmFrames && !audio.ended;
		if (!inputEnded && (videoNeedsInput || audioNeedsInput))
		{
			if (!readPacket(progress))
				return Step::Error;
			return needInput ? Step::NeedInput : progress ? Step::Progress : Step::Waiting;
		}
		return Step::Waiting;
	}

	void consumeVideo()
	{
		consumedVideo = videoTime;
		av_frame_unref(video.frame.get());
		image.reset();
		video.ready = videoPrepared = false;
		if (videoIndex >= 0)
			videoIndex = videoIndex < std::numeric_limits<int64_t>::max() ? videoIndex + 1 : -1;
	}

	bool rewindInput()
	{
		// Some demuxers index only nonnegative timestamps. A successful seek
		// there can still omit the first video frame and audio priming packet.
		// Reopen from byte zero to reset demuxer EOF and retain the fixed origin.
		if (avio_seek(input->get(), 0, SEEK_SET) != 0)
			return fail(AsyncVideoError::Seek, "rewind", "Could not rewind media input");
		AVFormatContext* fresh = nullptr;
		const int result = probe(fresh);
		const auto matches = [&](const Track& track) {
			if (!track.stream)
				return true;
			const auto index = static_cast<unsigned int>(track.stream->index);
			return index < fresh->nb_streams &&
				fresh->streams[index]->codecpar->codec_id == track.stream->codecpar->codec_id &&
				av_cmp_q(fresh->streams[index]->time_base, track.stream->time_base) == 0;
		};
		if (result < 0 || !matches(video) || !matches(audio))
		{
			avformat_close_input(&fresh);
			return fail(AsyncVideoError::Seek, "rewind", "Could not reopen selected media streams", result);
		}
		for (auto* track : {&video, &audio})
			if (track->stream)
				track->stream = fresh->streams[track->stream->index];
		avformat_close_input(&format);
		format = fresh;
		return true;
	}

	bool seekDemuxer(int64_t absolute, bool enableAudio)
	{
		// Seek the shared demuxer before the target, preserving audio decoder preroll.
		const auto preroll = std::max<int64_t>(0, audio.codec ? av_rescale_q(audio.codec->seek_preroll,
			AVRational{1, std::max(1, audio.codec->sample_rate)}, microBase) : 0);
		const auto requiredPreroll = std::max<int64_t>(preroll, AV_TIME_BASE);
		int64_t position;
		if (!checkedSubtract(absolute, requiredPreroll, position))
			position = std::numeric_limits<int64_t>::min() + 1;
		const bool vp9Alpha = ffmpeg::Vp9Alpha::tagged(*video.stream);
		if ((origin < 0 || vp9Alpha) && position <= origin)
			return rewindInput();
		// Do not clamp this to the common origin: MOV/AAC may carry a negative
		// priming packet even when both stream start_time values are zero.
		// At the origin seek on audio to retain the priming packet. Further in,
		// an audio seek can leave a flushed AV1 Surface decoder or the two
		// VP9 decoders without references. Anchor preroll on the video track.
		const auto* seekStream = enableAudio ? audio.stream : nullptr;
		const bool videoAnchor = position > origin && (vp9Alpha ||
			(seekStream && nativeOutput && video.stream->codecpar->codec_id == AV_CODEC_ID_AV1));
		if (videoAnchor)
			seekStream = video.stream;
		const auto seekBase = seekStream ? seekStream->time_base : microBase;
		const int seekIndex = seekStream ? seekStream->index : -1;
		int64_t seekTimestamp, maxTimestamp;
		if (!rescaleTimestamp(position, microBase, seekBase, seekTimestamp) ||
			!rescaleTimestamp(absolute, microBase, seekBase, maxTimestamp))
			return fail(AsyncVideoError::Seek, "seek", "Seek timestamp cannot be represented in selected stream time base");
		if (!videoAnchor && seekStream && seekStream->start_time != AV_NOPTS_VALUE && audio.codec->initial_padding > 0)
		{
			int64_t padding, firstPacket;
			if (!rescaleTimestamp(audio.codec->initial_padding, AVRational{1, std::max(1, audio.codec->sample_rate)}, seekBase, padding) ||
				!checkedSubtract(seekStream->start_time, padding, firstPacket))
				return fail(AsyncVideoError::Seek, "seek", "Audio priming seek timestamp overflow");
			// A request earlier than the first indexed sample may be rejected.
			// Padding chooses the preroll seek point; libavcodec alone trims it.
			seekTimestamp = std::max(seekTimestamp, firstPacket);
		}
		int result = avformat_seek_file(format, seekIndex, std::numeric_limits<int64_t>::min(),
			seekTimestamp, videoAnchor ? seekTimestamp : maxTimestamp, AVSEEK_FLAG_BACKWARD);
		if (result < 0 && position < origin)
		{
			// Some containers reject a request before their legal seek range.
			// Retry its origin without inventing codec-delay sample trimming.
			int64_t originTimestamp;
			if (!rescaleTimestamp(origin, microBase, seekBase, originTimestamp))
				return fail(AsyncVideoError::Seek, "seek", "Seek origin timestamp overflow");
			result = avformat_seek_file(format, seekIndex, std::numeric_limits<int64_t>::min(), originTimestamp, maxTimestamp, AVSEEK_FLAG_BACKWARD);
		}
		if (result < 0)
			return fail(AsyncVideoError::Seek, "seek", "Demuxer could not seek to requested media time", result);
		return true;
	}

	bool seek(double seconds, bool enableAudio)
	{
		// A failed Surface pairing needs a new reader and codec, not a flush.
		if (acquireFailed && !fallbackToSoftware(-1))
			return false;
		error = AsyncVideoError::None;
		backend = 0;
		stage.clear();
		detail.clear();
		if (!std::isfinite(seconds) || seconds < 0 || seconds > static_cast<double>(std::numeric_limits<int64_t>::max() / AV_TIME_BASE) ||
			metadata.duration > 0 && seconds > metadata.duration)
			return fail(AsyncVideoError::Seek, "seek", "Invalid media seek target");
		const int64_t time = static_cast<int64_t>(std::llround(seconds * AV_TIME_BASE));
		int64_t absolute;
		if (!checkedAdd(origin, time, absolute))
			return fail(AsyncVideoError::Seek, "seek", "Media seek timestamp overflow");
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
		// Drain the single outstanding Surface release before flushing. The
		// sink has already been reset to the new generation at this point.
		while (waiting)
		{
			if (!pollImage() && !fallbackToSoftware(-1))
				return false;
			if (waiting)
				std::this_thread::sleep_for(std::chrono::microseconds(300));
		}
#endif
		image.reset();
		if (!seekDemuxer(absolute, enableAudio))
			return false;
		history.clear();
		needKey = false;
		historyBytes = 0;
		consumedVideo = resumeFrom = AV_NOPTS_VALUE;
		for (auto* track : {&video, &audio})
		{
			track->packets.clear();
			av_frame_unref(track->frame.get());
			// A flushed AAC decoder can produce different PCM on replay.
			// Decode preroll from a fresh context as on first open.
			if (track == &audio && track->seen && track->codec && track->codec->codec_id == AV_CODEC_ID_AAC)
			{
				avcodec_free_context(&track->codec);
				if (!openTrack(*track, track->stream->index, AsyncVideoError::AudioDecode))
					return false;
			}
			else if (track->codec)
				track->io.flush(track->codec);
			track->ready = track->draining = track->seen = false;
			track->ended = !track->codec;
		}
		swr_free(&swr);
		av_channel_layout_uninit(&inputLayout);
		bytes = packets = 0;
		inputEnded = false;
		audioEnabled = enableAudio;
		audioPrepared = videoPrepared = resamplerEnded = false;
		pcmFrames = audioOffset = 0;
		discontinuity = 0;
		expectedAudio = lastVideoTime = AV_NOPTS_VALUE;
		lastVideoDuration = videoEnd = 0;
		target = time;
		seekKey = AV_NOPTS_VALUE;
		seekReads = 0;
		if (nativeOutput && target > 0 && video.stream->codecpar->codec_id == AV_CODEC_ID_AV1)
		{
			// The first picture at or after the target can itself be a
			// keyframe. Use one nominal frame interval only to find a
			// candidate. Actual packet timestamps decide whether it is safe.
			const auto rate = av_guess_frame_rate(format, video.stream, nullptr);
			const auto interval = validTimeBase(rate) ? av_rescale_q(1, av_inv_q(rate), microBase) : 0;
			int64_t last;
			if (interval <= 1 || !checkedAdd(absolute, interval - 1, last))
				last = absolute;
			const auto limit = av_rescale_q_rnd(last, microBase, video.stream->time_base, AV_ROUND_DOWN);
			const auto* key = avformat_index_get_entry_from_timestamp(video.stream, limit, AVSEEK_FLAG_BACKWARD);
			if (key && (key->flags & AVINDEX_KEYFRAME) && !(key->flags & AVINDEX_DISCARD_FRAME) &&
				key->timestamp <= limit)
				seekKey = key->timestamp;
		}
		targetSample = av_rescale_q(time, microBase, sampleBase);
		outputPosition = deliveredUntil = targetSample;
		videoIndex = 0;
		indexAfterSeek = true;
		error = AsyncVideoError::None;
		backend = 0;
		stage.clear();
		detail.clear();
		return true;
	}

	Info metadata;
	std::unique_ptr<ffmpeg::AvioInput> input;
	AVFormatContext* format = nullptr;
	const std::atomic<bool>* stop = nullptr;
#if CC_VIDEO_DMABUF
	int sharedSlots = 0;
#endif
	std::shared_ptr<native::Reader> nativeOutput;
	std::future<void> retiring;
	std::shared_ptr<native::Image> image;
	bool waiting = false, acquireFailed = false;
	Track video, audio;
	// Separate bounded history; it must never block demuxing audio.
	std::deque<Packet> history;
	size_t historyBytes = 0;
	bool needKey = false;
	int64_t consumedVideo = AV_NOPTS_VALUE, resumeFrom = AV_NOPTS_VALUE;
	VideoConverter converter;
	SwrContext* swr = nullptr;
	AVChannelLayout inputLayout{};
	AVSampleFormat inputFormat = AV_SAMPLE_FMT_NONE;
	int inputRate = 0;
	size_t bytes = 0, packets = 0;
	bool inputEnded = false, audioEnabled = true, needInput = false, estimated = false;
	bool budgetBlocked = false;
	bool indexAfterSeek = false;
	int64_t seekKey = AV_NOPTS_VALUE;
	size_t seekReads = 0;
	bool videoPrepared = false, audioPrepared = false, resamplerEnded = false, audioDiscontinuityHandled = false;
	int64_t origin = AV_NOPTS_VALUE, target = 0, targetSample = 0;
	int64_t videoTime = 0, videoDuration = 0, videoIndex = 0, videoEnd = 0;
	int64_t lastVideoTime = AV_NOPTS_VALUE, lastVideoDuration = 0;
	int64_t expectedAudio = AV_NOPTS_VALUE, outputPosition = 0;
	int64_t discontinuity = 0, deliveredUntil = 0;
	uint64_t gap = 0, overlap = 0;
	int audioOffset = 0, pcmFrames = 0;
	std::array<int16_t, chunkFrames * 2> pcm{};
	AsyncVideoError error = AsyncVideoError::None;
	int backend = 0;
	std::string stage, detail;
};

VideoAVDecoder::VideoAVDecoder() : impl(std::make_unique<Impl>()) {}
VideoAVDecoder::~VideoAVDecoder() = default;
bool VideoAVDecoder::open(cc::io::StreamPtr source, const std::atomic<bool>* stop, const PlaybackOptions& options)
{
	return impl->open(std::move(source), stop, options);
}
bool VideoAVDecoder::seek(double seconds, bool audioEnabled) { return impl->seek(seconds, audioEnabled); }
VideoAVDecoder::Step VideoAVDecoder::step(bool video, bool audio) { return impl->step(video, audio); }
const VideoAVDecoder::Info& VideoAVDecoder::info() const { return impl->metadata; }
bool VideoAVDecoder::hasHardwareDecoder() const { return impl->hasHardwareDecoder(); }
#if CC_VIDEO_LINUX_READBACK
bool VideoAVDecoder::deliveredHardware() const
{
	return impl->video.ready && impl->video.frame->opaque == &ffmpeg::Hardware::transferred;
}
#endif
#if CC_VIDEO_DMABUF
std::shared_ptr<native::Image> VideoAVDecoder::shareVideo()
{
	auto& track = impl->video;
	return native::importFrame(*track.codec, *track.frame, *track.stream->codecpar);
}
int VideoAVDecoder::hardwareQueueCapacity() const { return impl->sharedSlots; }
#else
int VideoAVDecoder::hardwareQueueCapacity() const { return native::queueCapacity(impl->nativeOutput); }
#endif
#if defined(_WIN32)
bool VideoAVDecoder::usesHardwareReadback() const { return d3d::usesReadback(impl->nativeOutput); }
#endif
bool VideoAVDecoder::fallbackToSoftware(double failedSeconds) { return impl->fallbackToSoftware(failedSeconds); }
void VideoAVDecoder::discardOldHistory(double seconds)
{
	impl->discardOldHistory(static_cast<int64_t>(std::llround(seconds * AV_TIME_BASE)));
}
bool VideoAVDecoder::canRecoverVideo() const
{
	return impl->hasHardwareDecoder() && impl->error == AsyncVideoError::Decode &&
		(impl->stage == "VideoToolbox" || impl->stage == "AHardwareBuffer" ||
		 impl->stage == "D3D11VA" || impl->stage == "send" ||
		 impl->stage == "receive" || impl->stage == "drain");
}
bool VideoAVDecoder::waitingForImage() const { return impl->waiting; }
std::shared_ptr<native::Image> VideoAVDecoder::nativeImage() const { return impl->image; }
bool VideoAVDecoder::hasVideo() const
{
	return impl->video.ready && impl->videoPrepared && !impl->waiting && (!impl->nativeOutput || impl->image);
}
VideoAVDecoder::Video VideoAVDecoder::video() const
{
	return {impl->videoIndex, static_cast<double>(impl->videoTime) / AV_TIME_BASE,
		static_cast<double>(impl->videoDuration) / AV_TIME_BASE};
}
bool VideoAVDecoder::convertVideo(uint8_t* rgba, int stride)
{
	auto* frame = impl->video.frame.get();
#if CC_VIDEO_LINUX_READBACK
	if (impl->hasHardwareDecoder())
	{
		const int status = impl->video.io.mapForConversion(impl->video.codec, frame);
		if (status < 0)
			return impl->fail(AsyncVideoError::Decode, "receive", "Hardware frame readback failed", status);
		if (!impl->validateBuffers(frame) || !impl->checkResidentBytes(frame))
			return false;
	}
#endif
	uint8_t* data[] = {rgba, nullptr, nullptr, nullptr};
	const int strides[] = {stride, 0, 0, 0};
	return impl->converter.convert(*frame, *impl->video.stream->codecpar,
		impl->metadata.width, impl->metadata.height, AV_PIX_FMT_RGBA, SWS_BILINEAR, data, strides) ||
		impl->fail(AsyncVideoError::Decode, "video convert", "RGBA conversion failed");
}
void VideoAVDecoder::consumeVideo() { impl->consumeVideo(); }
VideoAVDecoder::Audio VideoAVDecoder::audio() const { return {impl->pcm.data(), static_cast<size_t>(impl->pcmFrames)}; }
void VideoAVDecoder::consumeAudio() { impl->pcmFrames = 0; }
bool VideoAVDecoder::videoEnded() const { return impl->video.ended && !impl->video.ready; }
bool VideoAVDecoder::audioEnded() const { return !impl->audio.codec || !impl->audioEnabled || impl->audio.ended && impl->resamplerEnded && !impl->pcmFrames; }
double VideoAVDecoder::videoEndSeconds() const { return static_cast<double>(impl->videoEnd) / AV_TIME_BASE; }
size_t VideoAVDecoder::historyBytes() const { return impl->historyBytes; }
size_t VideoAVDecoder::packetBytes() const { return impl->bytes; }
size_t VideoAVDecoder::packetCount() const { return impl->packets; }
bool VideoAVDecoder::packetBudgetBlocked() const { return impl->budgetBlocked; }
bool VideoAVDecoder::timestampEstimated() const { return impl->estimated; }
uint64_t VideoAVDecoder::gapFrames() const { return impl->gap; }
uint64_t VideoAVDecoder::overlapFrames() const { return impl->overlap; }
AsyncVideoError VideoAVDecoder::error() const { return impl->error; }
int VideoAVDecoder::backendError() const { return impl->backend; }
const char* VideoAVDecoder::errorStage() const { return impl->stage.c_str(); }
const char* VideoAVDecoder::errorMessage() const { return impl->detail.c_str(); }
