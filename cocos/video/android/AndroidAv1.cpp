#include "AndroidAv1.h"
#include <array>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <dlfcn.h>
#include <media/NdkMediaCodec.h>
extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
}

namespace video
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		constexpr auto timeout = std::chrono::seconds(2);
		constexpr int planar420 = 19; // COLOR_FormatYUV420Planar
		using Format = std::unique_ptr<AMediaFormat, decltype(&AMediaFormat_delete)>;
		using GetRect = bool (*)(AMediaFormat*, const char*, int32_t*, int32_t*, int32_t*, int32_t*);
		// AMediaFormat_getRect was added after our minimum API level.
		const auto getRect = reinterpret_cast<GetRect>(dlsym(RTLD_DEFAULT, "AMediaFormat_getRect"));
	}

	struct AndroidAv1::Impl
	{
		AMediaCodec* codec = nullptr;
		bool started = false, draining = false, ended = false;
		int error = 0;
		ssize_t pending = -1;
		AMediaCodecBufferInfo info{};
		int width = 0, height = 0, stride = 0, slice = 0, left = 0, top = 0;
		AVRational timeBase{}, aspect{};
		AVColorSpace matrix{};
		AVColorRange range{};
		AVColorPrimaries primaries{};
		AVColorTransferCharacteristic transfer{};
		AVChromaLocation chroma{};

		// Use unique nonnegative MediaCodec timestamps as packet tags. This
		// preserves missing, negative and duplicate PTS without a us round trip.
		struct Timing
		{
			int64_t tag, pts, dts, duration;
			bool key;
		};
		int64_t nextTag = 1;
		std::array<Timing, 64> timings{};

		~Impl()
		{
			if (started)
				AMediaCodec_stop(codec);
			if (codec)
				AMediaCodec_delete(codec);
		}

		bool readLayout()
		{
			Format format(AMediaCodec_getOutputFormat(codec), AMediaFormat_delete);
			int32_t color, w, h;
			if (!format || !AMediaFormat_getInt32(format.get(), "color-format", &color) || color != planar420 ||
				!AMediaFormat_getInt32(format.get(), "width", &w) || w < width ||
				!AMediaFormat_getInt32(format.get(), "height", &h) || h < height)
				return false;
			stride = w;
			slice = h;
			AMediaFormat_getInt32(format.get(), "stride", &stride);
			AMediaFormat_getInt32(format.get(), "slice-height", &slice);
			if (!slice)
				slice = h;
			if (stride < w || slice < h || (stride & 1) || (slice & 1))
				return false;
			left = top = 0;
			int32_t right = w - 1, bottom = h - 1;
			if (!getRect || !getRect(format.get(), "crop", &left, &top, &right, &bottom))
			{
				AMediaFormat_getInt32(format.get(), "crop-left", &left);
				AMediaFormat_getInt32(format.get(), "crop-top", &top);
				AMediaFormat_getInt32(format.get(), "crop-right", &right);
				AMediaFormat_getInt32(format.get(), "crop-bottom", &bottom);
			}
			return left >= 0 && top >= 0 && !(left & 1) && !(top & 1) &&
				right >= left && right < w && right - left + 1 == width &&
				bottom >= top && bottom < h && bottom - top + 1 == height;
		}

		// Hold at most one output index. send() reports EAGAIN only after
		// acquiring a picture that receive() can return immediately.
		int poll(int64_t waitUs)
		{
			if (pending >= 0)
				return 0;
			if (ended)
				return AVERROR_EOF;
			const auto index = AMediaCodec_dequeueOutputBuffer(codec, &info, waitUs);
			if (index == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED)
				return readLayout() ? AVERROR(EAGAIN) : AVERROR_INVALIDDATA;
			if (index == AMEDIACODEC_INFO_OUTPUT_BUFFERS_CHANGED || index == AMEDIACODEC_INFO_TRY_AGAIN_LATER)
				return AVERROR(EAGAIN);
			if (index < 0)
				return AVERROR_EXTERNAL;
			ended = (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) != 0;
			if (info.size > 0 && !(info.flags & AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG))
			{
				pending = index;
				return 0;
			}
			if (AMediaCodec_releaseOutputBuffer(codec, index, false) != AMEDIA_OK || info.size < 0)
				return AVERROR_EXTERNAL;
			return ended ? AVERROR_EOF : AVERROR(EAGAIN);
		}

		int copyFrame(AVFrame* frame)
		{
			if ((!stride && !readLayout()) || info.presentationTimeUs <= 0)
				return AVERROR_INVALIDDATA;
			const auto& stamp = timings[info.presentationTimeUs % timings.size()];
			if (stamp.tag != info.presentationTimeUs)
				return AVERROR_INVALIDDATA;
			// NDK offset and getOutputBuffer's out_size are unreliable through
			// API 35. The returned pointer starts at the data, info.size bounds it.
			const auto area = static_cast<int64_t>(stride) * slice;
			if (area + area / 2 > info.size)
				return AVERROR_INVALIDDATA;
			size_t ignored;
			const auto* data = AMediaCodec_getOutputBuffer(codec, pending, &ignored);
			if (!data)
				return AVERROR_EXTERNAL;
			frame->width = width;
			frame->height = height;
			frame->format = AV_PIX_FMT_YUV420P;
			const int status = av_frame_get_buffer(frame, 32);
			if (status < 0)
				return status;
			for (int i = 0; i < 3; ++i)
			{
				const int shift = i != 0;
				const int pitch = stride >> shift;
				const auto base = i == 0 ? 0 : area + (i - 1) * (area / 4);
				const auto* src = data + base + (top >> shift) * pitch + (left >> shift);
				av_image_copy_plane(frame->data[i], frame->linesize[i], src, pitch,
					(width + shift) >> shift, (height + shift) >> shift);
			}
			frame->pts = stamp.pts;
			frame->pkt_dts = stamp.dts;
			frame->best_effort_timestamp = stamp.pts != AV_NOPTS_VALUE ? stamp.pts : stamp.dts;
			frame->duration = stamp.duration;
			frame->time_base = timeBase;
			frame->sample_aspect_ratio = aspect;
			frame->colorspace = matrix;
			frame->color_range = range;
			frame->color_primaries = primaries;
			frame->color_trc = transfer;
			frame->chroma_location = chroma;
			if (stamp.key)
				frame->flags |= AV_FRAME_FLAG_KEY;
			return 0;
		}
	};

	AndroidAv1::AndroidAv1() : impl(std::make_unique<Impl>()) {}
	AndroidAv1::~AndroidAv1() = default;

	std::shared_ptr<AndroidAv1> AndroidAv1::create(const AVCodecParameters& params, AVRational timeBase)
	{
		if (params.codec_id != AV_CODEC_ID_AV1 || params.width <= 0 || params.height <= 0 ||
			timeBase.num <= 0 || timeBase.den <= 0 || params.bits_per_raw_sample > 8 ||
			(params.format != AV_PIX_FMT_YUV420P && params.format != AV_PIX_FMT_YUVJ420P) ||
			params.color_trc == AVCOL_TRC_SMPTE2084 || params.color_trc == AVCOL_TRC_ARIB_STD_B67 ||
			av_image_check_size(params.width, params.height, 0, nullptr) < 0 ||
			params.extradata_size < 0 || (params.extradata_size && !params.extradata))
			return {};
		std::shared_ptr<AndroidAv1> result(new AndroidAv1());
		auto& s = *result->impl;
		// Selecting by MIME could reopen the hardware component that just failed.
		s.codec = AMediaCodec_createCodecByName("c2.android.av1.decoder");
		Format format(AMediaFormat_new(), AMediaFormat_delete);
		if (!s.codec || !format)
			return {};
		AMediaFormat_setString(format.get(), "mime", "video/av01");
		AMediaFormat_setInt32(format.get(), "width", params.width);
		AMediaFormat_setInt32(format.get(), "height", params.height);
		AMediaFormat_setInt32(format.get(), "color-format", planar420);
		if (params.extradata_size)
			AMediaFormat_setBuffer(format.get(), "csd-0", params.extradata, params.extradata_size);
		if (AMediaCodec_configure(s.codec, format.get(), nullptr, nullptr, 0) != AMEDIA_OK ||
			AMediaCodec_start(s.codec) != AMEDIA_OK)
			return {};
		s.started = true;
		s.width = params.width;
		s.height = params.height;
		s.timeBase = timeBase;
		s.aspect = params.sample_aspect_ratio;
		s.matrix = params.color_space;
		s.range = params.color_range;
		s.primaries = params.color_primaries;
		s.transfer = params.color_trc;
		s.chroma = params.chroma_location;
		return result;
	}

	int AndroidAv1::send(const AVPacket* packet)
	{
		auto& s = *impl;
		if (s.error)
			return s.error;
		if (s.draining || s.ended)
			return AVERROR_EOF;
		if (s.pending >= 0)
			return AVERROR(EAGAIN);
		if (packet && (packet->size <= 0 || !packet->data))
			return AVERROR_INVALIDDATA;
		const auto deadline = Clock::now() + timeout;
		ssize_t index;
		while ((index = AMediaCodec_dequeueInputBuffer(s.codec, 1000)) < 0)
		{
			if (index != AMEDIACODEC_INFO_TRY_AGAIN_LATER)
				return s.error = AVERROR_EXTERNAL;
			const int status = s.poll(1000);
			if (status == 0)
				return AVERROR(EAGAIN);
			if (status != AVERROR(EAGAIN))
				return s.error = status;
			if (Clock::now() >= deadline)
				return s.error = AVERROR(ETIMEDOUT);
		}
		if (packet)
		{
			size_t capacity = 0;
			auto* data = AMediaCodec_getInputBuffer(s.codec, index, &capacity);
			if (!data || static_cast<size_t>(packet->size) > capacity)
				return s.error = AVERROR_INVALIDDATA;
			std::memcpy(data, packet->data, packet->size);
			s.timings[s.nextTag % s.timings.size()] = {
				s.nextTag, packet->pts, packet->dts, packet->duration, (packet->flags & AV_PKT_FLAG_KEY) != 0};
		}
		if (AMediaCodec_queueInputBuffer(s.codec, index, 0, packet ? packet->size : 0,
			s.nextTag++, packet ? 0 : AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) != AMEDIA_OK)
			return s.error = AVERROR_EXTERNAL;
		s.draining = !packet;
		return 0;
	}

	int AndroidAv1::receive(AVFrame* frame)
	{
		auto& s = *impl;
		av_frame_unref(frame);
		if (s.error)
			return s.error;
		const auto deadline = Clock::now() + timeout;
		for (;;)
		{
			const auto status = s.poll(s.draining ? 5000 : 0);
			if (status == 0)
				break;
			if (status != AVERROR(EAGAIN))
				return s.error = status;
			if (!s.draining)
				return status;
			if (Clock::now() >= deadline)
				return s.error = AVERROR(ETIMEDOUT);
		}
		const auto result = s.copyFrame(frame);
		const auto released = AMediaCodec_releaseOutputBuffer(s.codec, s.pending, false);
		s.pending = -1;
		if (result < 0 || released != AMEDIA_OK)
		{
			av_frame_unref(frame);
			return s.error = result < 0 ? result : AVERROR_EXTERNAL;
		}
		return 0;
	}

	void AndroidAv1::flush()
	{
		auto& s = *impl;
		s.error = AMediaCodec_flush(s.codec) == AMEDIA_OK ? 0 : AVERROR_EXTERNAL;
		s.pending = -1;
		s.timings = {};
		s.draining = s.ended = false;
	}
}
