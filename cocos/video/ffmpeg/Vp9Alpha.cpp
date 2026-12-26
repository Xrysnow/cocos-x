#include "Vp9Alpha.h"
#include "FFPointer.h"
#include "video/NativeOutput.h"
#if defined(_WIN32)
#include "video/windows/D3DFrame.h"
#endif
#include <algorithm>
#include <climits>
#include <cstring>

namespace ffmpeg
{
	namespace
	{
		uint8_t maskTag;

		void releaseMask(void*, uint8_t* data)
		{
			auto* frame = reinterpret_cast<AVFrame*>(data);
			av_frame_free(&frame);
		}
	}

	Vp9Alpha::~Vp9Alpha()
	{
		avcodec_free_context(&decoder);
	}

	bool Vp9Alpha::tagged(const AVStream& stream)
	{
		if (stream.codecpar->codec_id != AV_CODEC_ID_VP9)
			return false;
		const auto* entry = av_dict_get(stream.metadata, "alpha_mode", nullptr, 0);
		return entry && std::strcmp(entry->value, "1") == 0;
	}

	bool Vp9Alpha::allowHardware([[maybe_unused]] const AVStream& stream)
	{
#if defined(_WIN32) || CC_VIDEO_LINUX_READBACK || CC_VIDEO_VT || (defined(__ANDROID__) && CC_VIDEO_NATIVE_OUTPUT)
		return true;
#else
		// Other native output paths only sample color planes.
		return !tagged(stream);
#endif
	}

	void Vp9Alpha::configure(AVCodecContext& color, const AVStream& stream)
	{
		// A software restart must build its own references from the replayed GOP.
		avcodec_free_context(&decoder);
		active = tagged(stream);
		if (active)
			color.flags |= AV_CODEC_FLAG_COPY_OPAQUE;
	}

	void Vp9Alpha::flush()
	{
		if (decoder)
			avcodec_flush_buffers(decoder);
	}

	int Vp9Alpha::payload(const AVPacket& packet, const uint8_t*& data)
	{
		size_t size = 0;
		const auto* side = av_packet_get_side_data(&packet, AV_PKT_DATA_MATROSKA_BLOCKADDITIONAL, &size);
		constexpr uint8_t id[] = {0, 0, 0, 0, 0, 0, 0, 1};
		if (!side || size < sizeof(id) || std::memcmp(side, id, sizeof(id)) != 0)
			return 0;
		size -= sizeof(id);
		if (!size || size > INT_MAX - AV_INPUT_BUFFER_PADDING_SIZE)
			return AVERROR_INVALIDDATA;
		data = side + sizeof(id);
		return static_cast<int>(size);
	}

	int Vp9Alpha::send(AVCodecContext& color, const AVPacket& packet) const
	{
		const uint8_t* data = nullptr;
		const auto size = payload(packet, data);
		if (size < 0) return size;
		AVPacket input = packet;
		input.opaque_ref = nullptr;
		if (!size)
			return avcodec_send_packet(&color, &input);

		// Let libavcodec pair the compressed mask with the corresponding picture
		// through frame threading, EAGAIN, preroll and drain. Never mutate a
		// demux packet: the audio worker can replay it after a hardware failure.
		input.opaque_ref = av_buffer_allocz(size + AV_INPUT_BUFFER_PADDING_SIZE);
		if (!input.opaque_ref)
			return AVERROR(ENOMEM);
		std::memcpy(input.opaque_ref->data, data, size);
		const int status = avcodec_send_packet(&color, &input);
		av_buffer_unref(&input.opaque_ref);
		return status;
	}

	int Vp9Alpha::open(const AVCodecContext& color, const AVFrame& frame)
	{
		const auto* codec = avcodec_find_decoder_by_name("vp9");
		if (!codec)
			return AVERROR_DECODER_NOT_FOUND;
		decoder = avcodec_alloc_context3(codec);
		if (!decoder)
			return AVERROR(ENOMEM);
		decoder->pkt_timebase = color.pkt_timebase;
		// FFmpeg checks the padded allocation before cropping to the visible size.
		const auto padded = [](int64_t n) { return (n + 63) & ~int64_t{63}; };
		decoder->max_pixels = std::min(color.max_pixels, padded(frame.width) * padded(frame.height));
		// VP9 has no display reorder. Disable frame threading so the mask for
		// one displayed WebM block is available before releasing its color.
		decoder->thread_count = 1;
#if defined(_WIN32) || CC_VIDEO_LINUX_READBACK || CC_VIDEO_VT
#if defined(_WIN32)
		constexpr auto hardware = AV_PIX_FMT_D3D11;
#elif CC_VIDEO_VT
		constexpr auto hardware = AV_PIX_FMT_VIDEOTOOLBOX;
#else
		constexpr auto hardware = AV_PIX_FMT_VAAPI;
#endif
		if (frame.format == hardware)
		{
			if (!color.hw_device_ctx)
				return AVERROR_INVALIDDATA;
			// The paired decoder slices stay alive for the same queue depth.
			decoder->extra_hw_frames = color.extra_hw_frames;
#if CC_VIDEO_VT
			// Both sessions must follow the same hardware-only VT policy.
			decoder->hwaccel_flags = color.hwaccel_flags;
#endif
			decoder->hw_device_ctx = av_buffer_ref(color.hw_device_ctx);
			if (!decoder->hw_device_ctx)
				return AVERROR(ENOMEM);
			decoder->get_format = [](AVCodecContext*, const AVPixelFormat* formats) {
				for (; *formats != AV_PIX_FMT_NONE; ++formats)
					if (*formats == hardware) return *formats;
				return AV_PIX_FMT_NONE;
			};
		}
#endif
		return avcodec_open2(decoder, codec, nullptr);
	}

	int Vp9Alpha::attach(const AVCodecContext& color, AVFrame& frame)
	{
		if (!frame.opaque_ref)
			return 0;
		const bool first = !decoder;
		if (first)
		{
			const int status = open(color, frame);
			if (status < 0)
			{
				avcodec_free_context(&decoder);
				return status;
			}
		}
		if (frame.opaque_ref->size <= AV_INPUT_BUFFER_PADDING_SIZE)
			return AVERROR_INVALIDDATA;
		AVPacket input{};
		input.buf = frame.opaque_ref;
		input.data = input.buf->data;
		input.size = static_cast<int>(input.buf->size - AV_INPUT_BUFFER_PADDING_SIZE);
		input.pts = frame.pts;
		input.dts = frame.pkt_dts;
		input.duration = frame.duration;
		auto alpha = newFramePtr();
		if (!alpha)
			return AVERROR(ENOMEM);
		int status = avcodec_send_packet(decoder, &input);
		av_buffer_unref(&frame.opaque_ref);
		if (status >= 0)
			status = avcodec_receive_frame(decoder, alpha.get());
		// An incomplete mask is an error, never a request for another color packet.
		if (status < 0 || alpha->pts != frame.pts || alpha->width != frame.width ||
			alpha->height != frame.height || alpha->decode_error_flags || (alpha->flags & AV_FRAME_FLAG_CORRUPT))
			return AVERROR_INVALIDDATA;
		const char* path = "software";
#if defined(_WIN32) || CC_VIDEO_LINUX_READBACK || CC_VIDEO_VT
		if (decoder->hw_device_ctx)
		{
			// Keep both pictures on the device. Only CPU output needs a transfer.
			const auto* pool = alpha->hw_frames_ctx ?
				reinterpret_cast<const AVHWFramesContext*>(alpha->hw_frames_ctx->data) : nullptr;
			if (!pool || !pool->device_ref || pool->device_ref->data != decoder->hw_device_ctx->data ||
				alpha->format != frame.format || pool->format != alpha->format || pool->sw_format != AV_PIX_FMT_NV12)
				return AVERROR_INVALIDDATA;
#if defined(_WIN32)
			if (!video::d3d::isDecoderFrame(*alpha, decoder->hw_device_ctx))
				return AVERROR_INVALIDDATA;
			path = "D3D11VA";
#elif CC_VIDEO_VT
			if (alpha->format != AV_PIX_FMT_VIDEOTOOLBOX || !alpha->data[3] ||
				pool->device_ctx != reinterpret_cast<AVHWDeviceContext*>(decoder->hw_device_ctx->data))
				return AVERROR_INVALIDDATA;
			path = "VideoToolbox";
#else
			if (alpha->format != AV_PIX_FMT_VAAPI)
				return AVERROR_INVALIDDATA;
			path = "VA-API";
#endif
		}
		else
#endif
		if ((alpha->format != AV_PIX_FMT_YUV420P && alpha->format != AV_PIX_FMT_YUVJ420P &&
			alpha->format != AV_PIX_FMT_NV12) || !alpha->data[0] || alpha->linesize[0] < frame.width)
			return AVERROR_INVALIDDATA;
		// opaque_ref is retained by av_frame_clone and av_frame_copy_props.
		// Keep opaque itself free for the hardware delivery marker.
		frame.opaque_ref = av_buffer_create(reinterpret_cast<uint8_t*>(alpha.get()), sizeof(AVFrame),
			releaseMask, &maskTag, AV_BUFFER_FLAG_READONLY);
		if (!frame.opaque_ref)
			return AVERROR(ENOMEM);
		alpha.release();
		if (first)
			VINFO("VP9 WebM alpha %dx%d: %s", frame.width, frame.height, path);
		return 0;
	}

	const AVFrame* Vp9Alpha::mask(const AVFrame& color)
	{
		return color.opaque_ref && av_buffer_get_opaque(color.opaque_ref) == &maskTag ?
			reinterpret_cast<const AVFrame*>(color.opaque_ref->data) : nullptr;
	}
}
