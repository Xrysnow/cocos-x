#include "Vp9Surfaces.h"
#include "AhbFrame.h"
#include "video/ffmpeg/Vp9Alpha.h"
#include <cstring>

namespace video::ahb
{
	namespace
	{
		uint8_t surfaceTag;
		constexpr size_t maxPending = 32;
	}

	Vp9Surfaces::Vp9Surfaces(AVCodecContext& color, const AVStream& stream)
	{
		auto rate = stream.avg_frame_rate;
		if (rate.num <= 0 || rate.den <= 0) rate = stream.r_frame_rate;
		if (rate.num > 0 && rate.den > 0 && av_q2d(rate) <= 240)
		{
			frameRate = static_cast<int>(av_rescale_rnd(rate.num, 1, rate.den, AV_ROUND_UP));
			if (av_opt_set_int(color.priv_data, "operating_rate", frameRate, 0) < 0)
				frameRate = 0;
		}
	}

	Vp9Surfaces::~Vp9Surfaces()
	{
		colors.clear();
		masks.clear();
		avcodec_free_context(&codec);
	}

	void Vp9Surfaces::flush()
	{
		draining = false;
		blocks.clear();
		colors.clear();
		masks.clear();
		if (codec) avcodec_flush_buffers(codec);
	}

	int Vp9Surfaces::open(const AVCodecContext& color)
	{
		reader = makeReader(color.extra_hw_frames);
		if (!reader) return AVERROR_EXTERNAL;
		codec = avcodec_alloc_context3(color.codec);
		if (!codec) return AVERROR(ENOMEM);
		codec->pkt_timebase = color.pkt_timebase;
		codec->width = color.width;
		codec->height = color.height;
		codec->profile = AV_PROFILE_VP9_0;
		if (frameRate) av_opt_set_int(codec->priv_data, "operating_rate", frameRate, 0);
		AVCodecParameters params{};
		params.codec_id = AV_CODEC_ID_VP9;
		params.width = color.width;
		params.height = color.height;
		if (!configure(*reader, codec, params)) return AVERROR_EXTERNAL;
		const auto status = avcodec_open2(codec, color.codec, nullptr);
		if (status >= 0)
			VINFO("VP9 WebM alpha %dx%d: second MediaCodec Surface, operating rate=%d",
				color.width, color.height, frameRate);
		return status;
	}

	int Vp9Surfaces::poll(AVCodecContext& decoder, Outputs& output)
	{
		if (output.size() >= maxPending) return AVERROR_INVALIDDATA;
		auto frame = ffmpeg::newFramePtr();
		if (!frame) return AVERROR(ENOMEM);
		const auto status = avcodec_receive_frame(&decoder, frame.get());
		if (status >= 0) output.push_back(std::move(frame));
		return status;
	}

	int Vp9Surfaces::submit(AVCodecContext& decoder, const AVPacket* packet, Outputs& output)
	{
		// A Surface can have a queued input while its peer is still waiting
		// for output. Receiving consumes that input even if no picture is
		// ready. Retry only this decoder; never submit a WebM block twice.
		for (size_t attempt = 0; attempt < maxPending; ++attempt)
		{
			const int status = avcodec_send_packet(&decoder, packet);
			if (status != AVERROR(EAGAIN)) return status;
			const auto result = poll(decoder, output);
			if (result < 0 && result != AVERROR(EAGAIN)) return result;
		}
		return AVERROR_INVALIDDATA;
	}

	int Vp9Surfaces::send(AVCodecContext& color, const AVPacket* packet)
	{
		const auto status = submit(color, packet, colors);
		if (status < 0) return status;
		if (!packet)
		{
			draining = true;
			return codec ? submit(*codec, nullptr, masks) : 0;
		}
		if (blocks.size() >= maxPending || packet->pts == AV_NOPTS_VALUE)
			return AVERROR_INVALIDDATA;
		const uint8_t* data = nullptr;
		const auto size = ffmpeg::Vp9Alpha::payload(*packet, data);
		if (size < 0) return size;
		blocks.push_back({packet->pts, size != 0});
		if (!size) return 0;
		if (!codec)
		{
			const auto result = open(color);
			if (result < 0) return result;
		}
		auto input = ffmpeg::newPacketPtr();
		if (!input || av_new_packet(input.get(), size) < 0) return AVERROR(ENOMEM);
		std::memcpy(input->data, data, size);
		input->pts = packet->pts;
		input->dts = packet->dts;
		input->duration = packet->duration;
		input->flags = packet->flags & AV_PKT_FLAG_KEY;
		return submit(*codec, input.get(), masks);
	}

	int Vp9Surfaces::receive(AVCodecContext& color, AVFrame& frame)
	{
		// Keep both decoders fed while the previous pair waits for its
		// Surface fences. Release the entire tail when draining a short clip.
		if (codec && !draining && blocks.size() < 3) return AVERROR(EAGAIN);
		const auto status = colors.empty() ? poll(color, colors) : 0;
		if (status == AVERROR_EOF && !blocks.empty()) return AVERROR_INVALIDDATA;
		if (status < 0 && status != AVERROR(EAGAIN)) return status;
		if (!blocks.empty() && blocks.front().masked && masks.empty())
		{
			const auto result = poll(*codec, masks);
			if (result == AVERROR_EOF) return AVERROR_INVALIDDATA;
			if (result < 0) return result;
		}
		if (status < 0) return status;
		auto& pending = colors.front();
		if (blocks.empty() || pending->pts != blocks.front().pts || pending->format != AV_PIX_FMT_MEDIACODEC)
		{
			VERRO("VP9 color output does not match WebM block: pts=%lld expected=%lld format=%d",
				(long long)pending->pts, (long long)(blocks.empty() ? AV_NOPTS_VALUE : blocks.front().pts), pending->format);
			return AVERROR_INVALIDDATA;
		}
		if (blocks.front().masked)
		{
			auto alpha = std::move(masks.front());
			masks.pop_front();
			if (alpha->format != AV_PIX_FMT_MEDIACODEC || alpha->pts != pending->pts ||
				alpha->width != pending->width || alpha->height != pending->height ||
				alpha->decode_error_flags || (alpha->flags & AV_FRAME_FLAG_CORRUPT))
			{
				VERRO("VP9 mask %dx%d pts=%lld does not match color %dx%d pts=%lld",
					alpha->width, alpha->height, (long long)alpha->pts,
					pending->width, pending->height, (long long)pending->pts);
				return AVERROR_INVALIDDATA;
			}
			auto pair = std::make_unique<Mask>(Mask{reader, std::move(alpha)});
			av_buffer_unref(&pending->opaque_ref);
			pending->opaque_ref = av_buffer_create(reinterpret_cast<uint8_t*>(pair.get()), sizeof(Mask),
				[](void*, uint8_t* data) { delete reinterpret_cast<Mask*>(data); },
				&surfaceTag, AV_BUFFER_FLAG_READONLY);
			if (!pending->opaque_ref) return AVERROR(ENOMEM);
			pair.release();
		}
		blocks.pop_front();
		av_frame_unref(&frame);
		av_frame_move_ref(&frame, pending.get());
		colors.pop_front();
		return 0;
	}

	const Vp9Surfaces::Mask* Vp9Surfaces::mask(const AVFrame& frame)
	{
		return frame.opaque_ref && av_buffer_get_opaque(frame.opaque_ref) == &surfaceTag ?
			reinterpret_cast<const Mask*>(frame.opaque_ref->data) : nullptr;
	}
}
