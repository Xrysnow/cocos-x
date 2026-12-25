#include "FFHardware.h"
#if CC_VIDEO_LINUX_READBACK
#include <dlfcn.h>
extern "C" {
#include <libavutil/pixdesc.h>
}
#endif

using namespace ffmpeg;

#if CC_VIDEO_LINUX_READBACK
namespace
{
	// Both VAAPI formats have two planes. A mapped i965 surface can be
	// uncached: swscale or a regular memcpy on it can stall the audio worker.
	int copyPlanes(AVFrame& output, const AVFrame& source, AVPixelFormat format, AVFrame* scratch)
	{
		auto& target = scratch ? *scratch : output;
		if (target.width != source.width || target.height != source.height ||
			target.format != format || !av_frame_is_writable(&target))
		{
			av_frame_unref(&target);
			target.format = format;
			target.width = source.width;
			target.height = source.height;
			const int status = av_frame_get_buffer(&target, 64);
			if (status < 0)
				return status;
		}

		const ptrdiff_t srcStride[4] = {source.linesize[0], source.linesize[1]};
		const ptrdiff_t dstStride[4] = {target.linesize[0], target.linesize[1]};
		const uint8_t* planes[4] = {source.data[0], source.data[1]};
		const auto aligned = [](const uint8_t* p, ptrdiff_t stride) {
			return reinterpret_cast<uintptr_t>(p) % 64 == 0 && stride > 0 && stride % 64 == 0;
		};
		if (aligned(planes[0], srcStride[0]) && aligned(planes[1], srcStride[1]) &&
			aligned(target.data[0], dstStride[0]) && aligned(target.data[1], dstStride[1]))
			av_image_copy_uc_from(target.data, dstStride, planes, srcStride, format, source.width, source.height);
		else if (const int status = av_frame_copy(&target, &source); status < 0)
			return status;
		return scratch ? av_frame_ref(&output, scratch) : 0;
	}

	// Release the surface before conversion or insertion in a CPU queue.
	int mapVideo(AVFrame& output, const AVFrame& source, AVPixelFormat format, AVFrame* scratch)
	{
		auto* mapped = av_frame_alloc();
		if (!mapped)
			return AVERROR(ENOMEM);
		mapped->format = format;
		int result = av_hwframe_map(mapped, &source, AV_HWFRAME_MAP_READ | AV_HWFRAME_MAP_DIRECT);
		if (result >= 0 && (mapped->format != format || mapped->width < source.width ||
			mapped->height < source.height || !mapped->data[0] || !mapped->data[1] ||
			mapped->linesize[0] < av_image_get_linesize(format, source.width, 0) ||
			mapped->linesize[1] < av_image_get_linesize(format, source.width, 1)))
			result = AVERROR_INVALIDDATA;
		if (result >= 0)
		{
			mapped->width = source.width;
			mapped->height = source.height;
			result = copyPlanes(output, *mapped, format, scratch);
		}
		av_frame_free(&mapped);
		return result;
	}
}

int Hardware::download(AVCodecContext& context, AVFrame& frame, bool& preferMap, AVFrame* scratch)
{
	const auto* desc = av_pix_fmt_desc_get(static_cast<AVPixelFormat>(frame.format));
	if (!desc)
		return AVERROR_INVALIDDATA;
	if (!(desc->flags & AV_PIX_FMT_FLAG_HWACCEL))
		return 0; // get_format may have fallen back to software.
	const auto* pool = frame.hw_frames_ctx ?
		reinterpret_cast<const AVHWFramesContext*>(frame.hw_frames_ctx->data) : nullptr;
	if (!pool || !pool->device_ref || !context.hw_device_ctx ||
		pool->device_ref->data != context.hw_device_ctx->data ||
		pool->device_ctx != reinterpret_cast<AVHWDeviceContext*>(context.hw_device_ctx->data) ||
		pool->format != frame.format || (frame.flags & AV_FRAME_FLAG_CORRUPT) || frame.decode_error_flags)
		return AVERROR_INVALIDDATA;

	auto* cpu = av_frame_alloc();
	if (!cpu)
		return AVERROR(ENOMEM);
	const bool canMap = frame.format == AV_PIX_FMT_VAAPI &&
		(pool->sw_format == AV_PIX_FMT_NV12 || pool->sw_format == AV_PIX_FMT_P010LE);
	const bool mapFirst = canMap && preferMap;
	const auto map = [&] { return mapVideo(*cpu, frame, pool->sw_format, scratch); };
	int result = mapFirst ? map() : av_hwframe_transfer_data(cpu, &frame, 0);
	if (result < 0 && canMap)
	{
		av_frame_unref(cpu);
		result = mapFirst ? av_hwframe_transfer_data(cpu, &frame, 0) : map();
		if (result >= 0)
			preferMap = !mapFirst;
	}
	if (result >= 0 && (cpu->width != frame.width || cpu->height != frame.height ||
		!sws_isSupportedInput(static_cast<AVPixelFormat>(cpu->format))))
		result = AVERROR_INVALIDDATA;
	if (result >= 0)
		result = av_frame_copy_props(cpu, &frame);
	if (result >= 0)
	{
		cpu->opaque = &transferred;
		av_frame_unref(&frame);
		av_frame_move_ref(&frame, cpu);
	}
	av_frame_free(&cpu);
	return result;
}
#endif

AVPixelFormat Hardware::getFormat(AVCodecContext* ctx, const AVPixelFormat* pix_fmts)
{
	const auto targetFormat = static_cast<const AVCodecHWConfig*>(ctx->opaque)->pix_fmt;
	for (auto p = pix_fmts; *p != AV_PIX_FMT_NONE; p++)
	{
		if (*p == targetFormat)
			return *p;
	}
	return avcodec_default_get_format(ctx, pix_fmts);
}

std::vector<AVHWDeviceType> Hardware::getDeviceTypes()
{
	std::vector<AVHWDeviceType> ret;
	auto type = AV_HWDEVICE_TYPE_NONE;
	while ((type = av_hwdevice_iterate_types(type)) != AV_HWDEVICE_TYPE_NONE)
		ret.push_back(type);
	return ret;
}

bool Hardware::isSupported(const AVCodec* codec)
{
	return codec && avcodec_get_hw_config(codec, 0);
}

bool Hardware::isSupported(const AVCodec* codec, AVHWDeviceType type)
{
	auto types = getSupportedDeviceTypes(codec);
	for (auto& t : types)
	{
		if (t == type)
			return true;
	}
	return false;
}

std::vector<AVHWDeviceType> Hardware::getSupportedDeviceTypes(const AVCodec* codec)
{
	std::vector<AVHWDeviceType> ret;
	if (codec)
	{
		for (auto i = 0;; i++)
		{
			auto config = avcodec_get_hw_config(codec, i);
			if(!config)
				break;
			if (config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX)
			{
				ret.push_back(config->device_type);
			}
		}
	}
	return ret;
}

std::vector<const AVCodecHWConfig*> Hardware::getConfigs(const AVCodec* codec)
{
	std::vector<const AVCodecHWConfig*> ret;
	if (codec)
	{
		for (auto i = 0;; i++)
		{
			auto config = avcodec_get_hw_config(codec, i);
			if (!config)
				break;
			ret.push_back(config);
		}
	}
	return ret;
}

AVBufferRef* Hardware::createDeviceContext(AVCodecContext* codecCtx, const AVCodecHWConfig* config)
{
	if (!codecCtx || !config || !(config->methods&AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX))
		return nullptr;
#if CC_VIDEO_LINUX_READBACK
	// The Linux lite FFmpeg build can advertise VDPAU even when the
	// optional loader is missing. On X11 it would call a null entry point.
	if (config->device_type == AV_HWDEVICE_TYPE_VDPAU)
	{
		auto* library = dlopen("libvdpau.so.1", RTLD_LAZY | RTLD_LOCAL);
		if (!library)
			return nullptr;
		const bool available = dlsym(library, "vdp_device_create_x11") != nullptr;
		dlclose(library);
		if (!available)
			return nullptr;
	}
#endif
	AVBufferRef* hw_device_ctx = nullptr;
	int err;
	if ((err = av_hwdevice_ctx_create(&hw_device_ctx,
		config->device_type, nullptr, nullptr, 0)) < 0)
	{
		return nullptr;
	}
	codecCtx->hw_device_ctx = av_buffer_ref(hw_device_ctx);
	if (!codecCtx->hw_device_ctx)
	{
		av_buffer_unref(&hw_device_ctx);
		return nullptr;
	}
	codecCtx->opaque = const_cast<AVCodecHWConfig*>(config);
	codecCtx->get_format = getFormat;
	return hw_device_ctx;
}

AVPixelFormat Hardware::getHardwareFormat(const AVCodecHWConfig* config)
{
	if (config)
		return config->pix_fmt;
	return AV_PIX_FMT_NONE;
}

std::vector<AVPixelFormat> Hardware::getSoftwareFormats(AVBufferRef* deviceCtx)
{
	std::vector<AVPixelFormat> ret;
	if (deviceCtx)
	{
		auto constraints = av_hwdevice_get_hwframe_constraints(deviceCtx, nullptr);
		if (constraints && constraints->valid_sw_formats)
		{
			for (auto p = constraints->valid_sw_formats; *p != AV_PIX_FMT_NONE; p++)
				ret.push_back(*p);
		}
		av_hwframe_constraints_free(&constraints);
	}
	return ret;
}
