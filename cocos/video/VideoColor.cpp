#include "VideoColor.h"
#include "VideoCommon.h"
#include "NativeOutput.h"
extern "C"
{
#if CC_VIDEO_LINUX_READBACK
#include <libavutil/cpu.h>
#endif
#include <libavutil/pixdesc.h>
}

namespace video
{
	namespace
	{
#if CC_VIDEO_LINUX_READBACK && LIBSWSCALE_VERSION_MAJOR >= 10
		// sws_scale() processes a single slice even with a threaded context.
		// Configure the same matrix and flags as the serial converter below.
		SwsContext* parallelReadback(int width, int height, AVPixelFormat source, int flags)
		{
			const int threads = std::min(av_cpu_count(), width <= 1920 && source == AV_PIX_FMT_NV12 ? 2 : 4);
			if (threads < 2)
				return nullptr;
			auto* context = sws_alloc_context();
			if (!context)
				return nullptr;
			context->threads = threads;
			context->flags = flags;
			context->src_w = context->dst_w = width;
			context->src_h = context->dst_h = height;
			context->src_format = source;
			context->dst_format = AV_PIX_FMT_RGBA;
			if (sws_init_context(context, nullptr, nullptr) >= 0)
				return context;
			sws_freeContext(context);
			return nullptr;
		}

		bool convertReadback(SwsContext* context, const AVFrame& frame, uint8_t* pixels, int stride)
		{
			// The queue owns this slot until all slices return. Give libswscale a
			// refcounted view without letting it free or replace the caller's RGBA.
			auto* output = av_frame_alloc();
			if (!output)
				return false;
			output->width = frame.width;
			output->height = frame.height;
			output->format = AV_PIX_FMT_RGBA;
			output->data[0] = pixels;
			output->linesize[0] = stride;
			output->buf[0] = av_buffer_create(pixels, static_cast<size_t>(stride) * frame.height,
				[](void*, uint8_t*) {}, nullptr, 0);
			const bool ok = output->buf[0] && sws_scale_frame(context, output, &frame) >= 0 &&
				output->data[0] == pixels;
			av_frame_free(&output);
			return ok;
		}
#endif

		bool jpegRange(int format)
		{
			switch (format)
			{
			case AV_PIX_FMT_YUVJ420P:
			case AV_PIX_FMT_YUVJ422P:
			case AV_PIX_FMT_YUVJ444P:
			case AV_PIX_FMT_YUVJ440P:
			case AV_PIX_FMT_YUVJ411P:
				return true;
			default:
				return false;
			}
		}

		int coefficients(AVColorSpace space)
		{
			switch (space)
			{
			case AVCOL_SPC_BT709: return SWS_CS_ITU709;
			case AVCOL_SPC_BT470BG:
			case AVCOL_SPC_SMPTE170M: return SWS_CS_ITU601;
			case AVCOL_SPC_BT2020_NCL: return SWS_CS_BT2020;
			case AVCOL_SPC_FCC: return SWS_CS_FCC;
			case AVCOL_SPC_SMPTE240M: return SWS_CS_SMPTE240M;
			default: return -1;
			}
		}
	}

	VideoColor VideoColor::fromStream(const AVCodecParameters& stream)
	{
		auto range = stream.color_range;
		if (range == AVCOL_RANGE_UNSPECIFIED && jpegRange(stream.format))
			range = AVCOL_RANGE_JPEG;
		return {stream.color_space, range};
	}

	VideoColor VideoColor::resolve(const AVFrame& frame) const
	{
		auto result = *this;
		if (frame.colorspace != AVCOL_SPC_UNSPECIFIED)
			result.matrix = frame.colorspace;
		if (result.matrix == AVCOL_SPC_UNSPECIFIED)
			result.matrix = frame.width >= 1280 || frame.height > 576 ? AVCOL_SPC_BT709 : AVCOL_SPC_SMPTE170M;
		if (frame.color_range != AVCOL_RANGE_UNSPECIFIED)
			result.range = frame.color_range;
		if (result.range == AVCOL_RANGE_UNSPECIFIED)
			result.range = jpegRange(frame.format) ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG;
		return result;
	}

	VideoConverter::~VideoConverter()
	{
		reset();
	}

	void VideoConverter::reset()
	{
		sws_freeContext(context);
		context = nullptr;
	}

	bool VideoConverter::convert(const AVFrame& frame, const AVCodecParameters& stream,
		int width, int height, AVPixelFormat format, int flags,
		uint8_t* const* data, const int* strides)
	{
		const auto color = VideoColor::fromStream(stream).resolve(frame);
		const Settings next{frame.width, frame.height, frame.format, width, height, flags, format, color};
#if CC_VIDEO_LINUX_READBACK && LIBSWSCALE_VERSION_MAJOR >= 10
		const bool readback = width == frame.width && height == frame.height && width >= 1280 && height >= 720 &&
			format == AV_PIX_FMT_RGBA && (frame.format == AV_PIX_FMT_NV12 || frame.format == AV_PIX_FMT_P010LE);
#endif
		if (!context || settings != next)
		{
			reset();
			const auto source = static_cast<AVPixelFormat>(frame.format);
#if CC_VIDEO_LINUX_READBACK && LIBSWSCALE_VERSION_MAJOR >= 10
			if (readback)
				context = parallelReadback(width, height, source, flags);
#endif
			if (!context)
				context = sws_getContext(frame.width, frame.height, source, width, height, format, flags,
					nullptr, nullptr, nullptr);
			if (!context)
				return false;
			const auto desc = av_pix_fmt_desc_get(source);
			const int matrix = coefficients(color.matrix);
			if (matrix >= 0 && desc && desc->nb_components >= 3 &&
				!(desc->flags & (AV_PIX_FMT_FLAG_RGB | AV_PIX_FMT_FLAG_PAL | AV_PIX_FMT_FLAG_XYZ)))
			{
				const auto* table = sws_getCoefficients(matrix);
				if (!table || sws_setColorspaceDetails(context, table, color.range == AVCOL_RANGE_JPEG,
					table, 1, 0, 1 << 16, 1 << 16) < 0)
				{
					reset();
					return false;
				}
			}
			settings = next;
		}
#if CC_VIDEO_LINUX_READBACK && LIBSWSCALE_VERSION_MAJOR >= 10
		if (readback && context->threads > 1 && frame.buf[0] && strides[0] / 4 >= width &&
			convertReadback(context, frame, data[0], strides[0]))
			return true;
#endif
		return sws_scale(context, frame.data, frame.linesize, 0, frame.height, data, strides) == height;
	}
}
