#pragma once
#include "video/VideoCommon.h"
#include <dav1d/dav1d.h>
#include <cstring>
#include <limits>

namespace ffmpeg
{
	// Software fallback for Linux lite packages without FFmpeg's libdav1d wrapper.
	// The AVCodecContext holds stream parameters and is never opened in this mode.
	class Dav1dDecoder final
	{
	public:
		Dav1dDecoder() = default;
		Dav1dDecoder(const Dav1dDecoder&) = delete;
		Dav1dDecoder& operator=(const Dav1dDecoder&) = delete;
		~Dav1dDecoder() { if (context) dav1d_close(&context); }
		explicit operator bool() const { return context != nullptr; }

		bool open()
		{
			Dav1dSettings settings;
			dav1d_default_settings(&settings);
			settings.n_threads = 4;
			settings.max_frame_delay = 1;
			settings.frame_size_limit = 8192u * 8192u;
			return dav1d_open(&context, &settings) == 0;
		}

		void flush()
		{
			dav1d_flush(context);
			first = true;
			draining = false;
		}

		int send(const AVCodecContext& stream, const AVPacket* packet)
		{
			if (draining)
				return AVERROR_EOF;
			if (!packet)
			{
				draining = true;
				return 0;
			}
			if (!packet->data || packet->size <= 0 || stream.extradata_size < 0)
				return AVERROR_INVALIDDATA;
			// av1C starts with four configuration bytes. Only forward config OBUs.
			const auto* extra = stream.extradata;
			size_t prefix = first && extra ? stream.extradata_size : 0;
			if (prefix && extra[0] == 0x81)
			{
				if (prefix < 4)
					return AVERROR_INVALIDDATA;
				prefix -= 4;
				extra += 4;
			}
			Dav1dData input{};
			auto* data = dav1d_data_create(&input, prefix + packet->size);
			if (!data)
				return AVERROR(ENOMEM);
			if (prefix)
				std::memcpy(data, extra, prefix);
			std::memcpy(data + prefix, packet->data, packet->size);
			input.m.timestamp = packet->pts;
			input.m.duration = packet->duration;
			const int status = dav1d_send_data(context, &input);
			if (status < 0)
				dav1d_data_unref(&input);
			else
				first = false;
			return status;
		}

		int receive(AVFrame& output)
		{
			av_frame_unref(&output);
			Dav1dPicture picture{};
			const int result = dav1d_get_picture(context, &picture);
			if (result < 0)
				return draining && result == DAV1D_ERR(EAGAIN) ? AVERROR_EOF : result;

			const int status = copy(picture, output);
			dav1d_picture_unref(&picture);
			if (status < 0)
				av_frame_unref(&output);
			return status;
		}

	private:
		static int copy(const Dav1dPicture& picture, AVFrame& frame)
		{
			const auto& p = picture.p;
			if (p.layout != DAV1D_PIXEL_LAYOUT_I420 || (p.bpc != 8 && p.bpc != 10) ||
				!picture.seq_hdr || p.w <= 0 || p.h <= 0)
				return AVERROR(ENOSYS);
			frame.width = p.w;
			frame.height = p.h;
			const auto format = p.bpc == 8 ? AV_PIX_FMT_YUV420P : AV_PIX_FMT_YUV420P10;
			frame.format = format;
			const int result = av_frame_get_buffer(&frame, 0);
			if (result < 0)
				return result;
			const uint8_t* planes[4]{};
			int strides[4]{};
			for (int plane = 0; plane < 3; ++plane)
			{
				const auto stride = picture.stride[plane != 0];
				if (!picture.data[plane] || stride <= 0 || stride > std::numeric_limits<int>::max())
					return AVERROR_INVALIDDATA;
				planes[plane] = static_cast<const uint8_t*>(picture.data[plane]);
				strides[plane] = static_cast<int>(stride);
			}
			av_image_copy(frame.data, frame.linesize, planes, strides, format, p.w, p.h);
			frame.pts = frame.best_effort_timestamp = picture.m.timestamp;
			frame.duration = picture.m.duration;
			frame.colorspace = static_cast<AVColorSpace>(picture.seq_hdr->mtrx);
			frame.color_range = picture.seq_hdr->color_range ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG;
			frame.color_primaries = static_cast<AVColorPrimaries>(picture.seq_hdr->pri);
			frame.color_trc = static_cast<AVColorTransferCharacteristic>(picture.seq_hdr->trc);
			return 0;
		}

		Dav1dContext* context = nullptr;
		bool first = true;
		bool draining = false;
	};
}
