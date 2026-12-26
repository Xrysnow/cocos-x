#include "VTFrame.h"
#include "video/ffmpeg/Vp9Alpha.h"
#include "video/VideoCommon.h"
#include "base/threading/MessageQueue.h"
#include "gfx-agent/DeviceAgent.h"
#include "gfx-metal/MTLDevice.h"
#include "gfx-metal/MTLTexture.h"
#include "renderer/backend/gfx/TextureGFX.h"
#import <CoreVideo/CoreVideo.h>
extern "C"
{
#include <libavutil/hwcontext.h>
#include <libavutil/pixdesc.h>
}

#include <string_view>

namespace video::vt
{
	struct Cache
	{
		id<MTLDevice> device = nil;
		CVMetalTextureCacheRef ref = nullptr;
		~Cache() { if (ref) CFRelease(ref); }
	};

	// Called on the Sprite thread, shared by concurrent players on the same device.
	static std::shared_ptr<Cache> cacheForDevice()
	{
		auto* gfx = cc::gfx::CCMTLDevice::getInstance();
		if (!gfx) return {};
		auto device = static_cast<id<MTLDevice>>(gfx->getMTLDevice());
		if (!device) return {};
		static std::weak_ptr<Cache> current;
		auto cache = current.lock();
		if (cache && cache->device == device) return cache;
		cache = std::make_shared<Cache>();
		cache->device = device;
		if (CVMetalTextureCacheCreate(nullptr, nullptr, device, nullptr, &cache->ref) != kCVReturnSuccess)
			return {};
		current = cache;
		return cache;
	}

	struct Picture
	{
		CVPixelBufferRef pixels = nullptr;
		CVPixelBufferRef mask = nullptr;
		CVMetalTextureRef planes[3]{};
		std::shared_ptr<Cache> cache;
		~Picture()
		{
			for (auto plane : planes)
				if (plane) CFRelease(plane);
			if (pixels) CVPixelBufferRelease(pixels);
			if (mask) CVPixelBufferRelease(mask);
		}
	};

	bool Image::hasAlpha() const
	{
		return picture && picture->mask;
	}

	static bool isHDR(AVColorTransferCharacteristic transfer)
	{
		return transfer == AVCOL_TRC_SMPTE2084 || transfer == AVCOL_TRC_ARIB_STD_B67;
	}

	struct Reader
	{
		std::shared_ptr<PoolState> pool = std::make_shared<PoolState>();
		VideoColor color;
		int depth = 0;
		int width = 0, height = 0;
		// Only compared while the codec and its output frame own device references.
		const AVHWDeviceContext* hardwareOnlyDevice = nullptr;
	};

	static bool requiresHardware(const AVCodecContext& ctx)
	{
#ifdef AV_HWACCEL_FLAG_ALLOW_SOFTWARE
		// This avbuild maps a clear ALLOW_SOFTWARE bit to VT's RequireHardware
		// for all four decoders. Other builds may only EnableHardware (e.g. HEVC).
		// Recheck the session specification when updating the bundled framework.
		if (@available(macOS 10.9, iOS 17.0, tvOS 17.0, visionOS 1.0, *))
			return !(ctx.hwaccel_flags & AV_HWACCEL_FLAG_ALLOW_SOFTWARE) &&
				avcodec_version() == AV_VERSION_INT(63, 1, 101) &&
				std::string_view(av_version_info()) == "ad500d5-avbuild";
#endif
		return false;
	}

	std::shared_ptr<Reader> makeReader(int requested)
	{
		auto reader = std::make_shared<Reader>();
		reader->depth = requested;
		return reader;
	}

	int queueCapacity(const std::shared_ptr<Reader>& reader)
	{
		return reader ? reader->depth : 0;
	}

	const char* decoderName(const AVCodecParameters& params)
	{
		if (params.codec_id != AV_CODEC_ID_H264 && params.codec_id != AV_CODEC_ID_HEVC &&
			params.codec_id != AV_CODEC_ID_VP9 && params.codec_id != AV_CODEC_ID_AV1)
			return nullptr;
		if (isHDR(params.color_trc)) return nullptr;
		if (const auto* format = av_pix_fmt_desc_get(static_cast<AVPixelFormat>(params.format)))
		{
			const int depth = format->comp[0].depth;
			if (format->nb_components != 3 || format->log2_chroma_w != 1 || format->log2_chroma_h != 1 ||
				(depth != 8 && depth != 10)) return nullptr;
		}
		const auto* decoder = avcodec_find_decoder(params.codec_id);
		if (!decoder) return nullptr;
		for (int i = 0; const auto* config = avcodec_get_hw_config(decoder, i); ++i)
			if (config->device_type == AV_HWDEVICE_TYPE_VIDEOTOOLBOX &&
				config->pix_fmt == AV_PIX_FMT_VIDEOTOOLBOX &&
				(config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX))
				return decoder->name;
		return nullptr;
	}

	bool configure(Reader& reader, AVCodecContext* ctx, const AVCodecParameters& params)
	{
		if (!ctx || params.width <= 0 || params.height <= 0 || params.width % 2 || params.height % 2)
			return false;
		reader.width = params.width;
		reader.height = params.height;
		reader.color = VideoColor::fromStream(params);
		const int requested = reader.depth;
		reader.depth = nativeQueueDepth(params.width, params.height, requested);
#if TARGET_OS_OSX
		// At 8K, a single free slot serializes VP9 decoding with the display tick.
		// Allow a second picture in flight without raising the budget for larger frames.
		if (!requested && reader.depth == 2 && params.codec_id == AV_CODEC_ID_VP9 &&
			int64_t(params.width) * params.height <= 8192 * 4608)
			reader.depth = 3;
#endif
		if (!reader.depth || av_hwdevice_ctx_create(&ctx->hw_device_ctx, AV_HWDEVICE_TYPE_VIDEOTOOLBOX,
			nullptr, nullptr, 0) < 0)
			return false;
#ifdef AV_HWACCEL_FLAG_ALLOW_SOFTWARE
		ctx->hwaccel_flags &= ~AV_HWACCEL_FLAG_ALLOW_SOFTWARE;
#endif
		if (requiresHardware(*ctx))
			reader.hardwareOnlyDevice = reinterpret_cast<const AVHWDeviceContext*>(ctx->hw_device_ctx->data);
		ctx->get_format = [](AVCodecContext*, const AVPixelFormat* formats) {
			for (; *formats != AV_PIX_FMT_NONE; ++formats)
				if (*formats == AV_PIX_FMT_VIDEOTOOLBOX) return AV_PIX_FMT_VIDEOTOOLBOX;
			return AV_PIX_FMT_NONE;
		};
		return true;
	}

	std::shared_ptr<Image> acquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational, const std::atomic<bool>& stop)
	{
		if (!reader || stop || frame.format != AV_PIX_FMT_VIDEOTOOLBOX || !frame.data[3] ||
			frame.width != reader->width || frame.height != reader->height ||
			frame.crop_left || frame.crop_top || frame.crop_right || frame.crop_bottom)
			return {};
		auto pixels = reinterpret_cast<CVPixelBufferRef>(frame.data[3]);
		const auto fmt = CVPixelBufferGetPixelFormatType(pixels);
		const bool tenBit = fmt == kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange ||
			fmt == kCVPixelFormatType_420YpCbCr10BiPlanarFullRange;
		const bool full = fmt == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange ||
			fmt == kCVPixelFormatType_420YpCbCr10BiPlanarFullRange;
		if (isHDR(frame.color_trc) || (!tenBit && !full && fmt != kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange) ||
			CVPixelBufferGetPlaneCount(pixels) != 2 || !CVPixelBufferGetIOSurface(pixels))
			return {};
		for (size_t i = 0; i != 2; ++i)
			if (CVPixelBufferGetWidthOfPlane(pixels, i) != (size_t(frame.width) >> i) ||
				CVPixelBufferGetHeightOfPlane(pixels, i) != (size_t(frame.height) >> i))
				return {};
		auto color = reader->color.resolve(frame);
		if (color.matrix != AVCOL_SPC_BT709 && color.matrix != AVCOL_SPC_SMPTE170M &&
			color.matrix != AVCOL_SPC_BT470BG) return {};
		color.range = full ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG;
		auto image = std::make_shared<Image>();
		image->pool = reader->pool;
		image->color = color;
		image->tenBit = tenBit;
		// A VT pixel format alone also occurs with software sessions. Require a
		// decoded frame from the very device configured for hardware-only use.
		if (reader->hardwareOnlyDevice && frame.hw_frames_ctx)
		{
			const auto* frames = reinterpret_cast<const AVHWFramesContext*>(frame.hw_frames_ctx->data);
			image->hardwareDecoded = frames->device_ctx == reader->hardwareOnlyDevice;
		}
		image->width = frame.width;
		image->height = frame.height;
		image->picture = std::make_shared<Picture>();
		image->picture->pixels = CVPixelBufferRetain(pixels);
		if (const auto* alpha = ffmpeg::Vp9Alpha::mask(frame))
		{
			// Only the full-resolution Y plane carries coverage. Never expand
			// its range, even when the buffer is tagged as video range.
			if (alpha->format != AV_PIX_FMT_VIDEOTOOLBOX || !alpha->data[3] || !alpha->hw_frames_ctx ||
				alpha->crop_left || alpha->crop_top || alpha->crop_right || alpha->crop_bottom)
				return {};
			auto mask = reinterpret_cast<CVPixelBufferRef>(alpha->data[3]);
			const auto format = CVPixelBufferGetPixelFormatType(mask);
			if ((format != kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange &&
				format != kCVPixelFormatType_420YpCbCr8BiPlanarFullRange) ||
				!CVPixelBufferGetIOSurface(mask) || CVPixelBufferGetPlaneCount(mask) != 2 ||
				CVPixelBufferGetWidthOfPlane(mask, 0) != image->width ||
				CVPixelBufferGetHeightOfPlane(mask, 0) != image->height)
				return {};
			const auto* frames = reinterpret_cast<const AVHWFramesContext*>(alpha->hw_frames_ctx->data);
			image->hardwareDecoded = image->hardwareDecoded && frames->device_ctx == reader->hardwareOnlyDevice;
			image->picture->mask = CVPixelBufferRetain(mask);
		}
		return image;
	}

	Acquire tryAcquire(const std::shared_ptr<Reader>& reader, AVFrame& frame, AVRational timeBase,
		const std::atomic<bool>& stop, std::shared_ptr<Image>& pending)
	{
		pending = acquire(reader, frame, timeBase, stop);
		return pending ? Acquire::Ready : Acquire::Failed;
	}

	static void bindPlanes(cc::gfx::CCMTLTexture* y, cc::gfx::CCMTLTexture* uv,
		cc::gfx::CCMTLTexture* alpha, const std::shared_ptr<Picture>& picture)
	{
		y->setVideoPlane(CVMetalTextureGetTexture(picture->planes[0]), picture);
		uv->setVideoPlane(CVMetalTextureGetTexture(picture->planes[1]), picture);
		if (alpha) alpha->setVideoPlane(CVMetalTextureGetTexture(picture->planes[2]), picture);
	}

	bool publish(cc::backend::TextureBackend* y, cc::backend::TextureBackend* uv,
		const std::shared_ptr<Image>& image, cc::backend::TextureBackend* alpha)
	{
		using namespace cc;
		if (!image || image->pool->failed || !y || !uv || image->hasAlpha() != bool(alpha)) return false;
		auto* device = cc::gfx::CCMTLDevice::getInstance();
		if (!device || std::max(image->width, image->height) > device->getCapabilities().maxTextureSize)
			return false;
		const auto& picture = image->picture;
		picture->cache = cacheForDevice();
		if (!picture->cache) return false;
		// A paused picture can be published more than once.
		for (size_t i = 0; i != (alpha ? 3 : 2); ++i)
		{
			if (picture->planes[i]) continue;
			const auto pixels = i == 2 ? picture->mask : picture->pixels;
			const size_t plane = i == 1 ? 1 : 0;
			const auto format = i == 2 ? MTLPixelFormatR8Unorm : image->tenBit ?
				(i ? MTLPixelFormatRG16Unorm : MTLPixelFormatR16Unorm) :
				(i ? MTLPixelFormatRG8Unorm : MTLPixelFormatR8Unorm);
			const auto width = CVPixelBufferGetWidthOfPlane(pixels, plane);
			const auto height = CVPixelBufferGetHeightOfPlane(pixels, plane);
			const auto result = CVMetalTextureCacheCreateTextureFromImage(nullptr, picture->cache->ref,
				pixels, nullptr, format, width, height, plane, &picture->planes[i]);
			if (result || !picture->planes[i] || !CVMetalTextureGetTexture(picture->planes[i]))
				return false;
		}
		// Prepare every plane before replacing any binding on the render thread.
		auto token = [](backend::TextureBackend* backend) {
			auto* key = static_cast<cc::backend::Texture2DGFX*>(backend)->prepareVideoBinding();
			return key ? static_cast<gfx::CCMTLTexture*>(const_cast<gfx::Texture*>(key->getRaw())) : nullptr;
		};
		auto* luma = token(y);
		auto* chroma = token(uv);
		auto* mask = alpha ? token(alpha) : nullptr;
		if (!luma || !chroma || (alpha && !mask)) return false;
		if (auto* agent = gfx::DeviceAgent::getInstance())
		{
			ENQUEUE_MESSAGE_4(agent->getMessageQueue(), BindVideoPlanes,
				first, luma, second, chroma, third, mask, owner, picture, {
					bindPlanes(first, second, third, owner);
				});
		}
		else
			bindPlanes(luma, chroma, mask, picture);
		return true;
	}
}
