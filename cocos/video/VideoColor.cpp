#include "VideoColor.h"
#include "VideoCommon.h"
extern "C"
{
#include <libavutil/pixdesc.h>
}

namespace video
{
	namespace
	{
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
		if (!context || settings != next)
		{
			reset();
			const auto source = static_cast<AVPixelFormat>(frame.format);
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
		return sws_scale(context, frame.data, frame.linesize, 0, frame.height, data, strides) == height;
	}
}
