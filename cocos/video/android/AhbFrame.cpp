#include "AhbFrame.h"
#include "Vp9Surfaces.h"
#include "video/VideoCommon.h"
#include "platform/android/jni/JniHelper.h"
#include <android/hardware_buffer.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#include <media/NdkImageReader.h>
#include <dlfcn.h>
#include <chrono>
#include <thread>
extern "C"
{
#include <libavcodec/mediacodec.h>
#include <libavutil/hwcontext_mediacodec.h>
}

namespace video::ahb
{
	namespace
	{
		// These calls postdate the application's minimum API 24. Both DSOs
		// are already linked by the app. No API 26 symbols in the import table.
		template<class T> T resolve(const char* name)
		{
			return reinterpret_cast<T>(dlsym(RTLD_DEFAULT, name));
		}
		const auto listen = resolve<media_status_t (*)(AImageReader*, AImageReader_BufferRemovedListener*)>(
			"AImageReader_setBufferRemovedListener");
		const auto next = resolve<media_status_t (*)(AImageReader*, AImage**, int*)>(
			"AImageReader_acquireNextImageAsync");
		const auto returnAsync = resolve<void (*)(AImage*, int)>("AImage_deleteAsync");
		const auto getId = resolve<int (*)(const AHardwareBuffer*, uint64_t*)>("AHardwareBuffer_getId");
		const auto make = resolve<media_status_t (*)(int32_t, int32_t, int32_t, uint64_t,
			int32_t, AImageReader**)>("AImageReader_newWithUsage");
		const auto getBuffer = resolve<media_status_t (*)(const AImage*, AHardwareBuffer**)>(
			"AImage_getHardwareBuffer");
		const auto describe = resolve<void (*)(const AHardwareBuffer*, AHardwareBuffer_Desc*)>(
			"AHardwareBuffer_describe");
	}

	struct Reader final
	{
		explicit Reader(int depth) : requestedDepth(depth) {}
		const int requestedDepth;
		int capacity = 0;
		AImageReader* handle = nullptr;
		int width = 0, height = 0;
		VideoColor streamColor;
		// Worker only. A failed acquire may leave an old image in the queue,
		// even after a codec flush or a seek to an identical timestamp.
		bool outstanding = false;
		bool warmed = false;
		std::shared_ptr<PoolState> pool = std::make_shared<PoolState>();
		~Reader()
		{
			if (handle)
			{
				listen(handle, nullptr);
				AImageReader_delete(handle);
			}
		}
	};

	Image::~Image()
	{
		if (image && acquireFence >= 0)
			returnAsync(image, acquireFence);
		else if (image)
			AImage_delete(image);
	}

	std::shared_ptr<Reader> makeReader(int requestedDepth)
	{
		if (!available() || !make || !getBuffer || !describe || !listen || !next || !returnAsync)
			return {};
		return std::make_shared<Reader>(requestedDepth);
	}

	int queueCapacity(const std::shared_ptr<Reader>& reader)
	{
		return reader ? reader->capacity : 0;
	}

	const char* decoderName(const AVCodecParameters& params)
	{
		if (params.width <= 0 || params.height <= 0 || params.bits_per_raw_sample > 8 ||
			(params.format != AV_PIX_FMT_YUV420P && params.format != AV_PIX_FMT_YUVJ420P) ||
			params.color_trc == AVCOL_TRC_SMPTE2084 || params.color_trc == AVCOL_TRC_ARIB_STD_B67)
			return nullptr;
		switch (params.color_space)
		{
		case AVCOL_SPC_UNSPECIFIED:
		case AVCOL_SPC_BT470BG:
		case AVCOL_SPC_SMPTE170M:
		case AVCOL_SPC_BT709:
		case AVCOL_SPC_BT2020_NCL:
			break;
		default:
			return nullptr; // No corresponding Vulkan sampler matrix.
		}

		const char* mime;
		const char* name;
		switch (params.codec_id)
		{
		case AV_CODEC_ID_H264:
			mime = "video/avc";
			name = "h264_mediacodec";
			break;
		case AV_CODEC_ID_HEVC:
			if (params.profile != AV_PROFILE_HEVC_MAIN)
				return nullptr;
			mime = "video/hevc";
			name = "hevc_mediacodec";
			break;
		case AV_CODEC_ID_VP9:
			if (params.profile != AV_PROFILE_VP9_0)
				return nullptr;
			mime = "video/x-vnd.on2.vp9";
			name = "vp9_mediacodec";
			break;
		case AV_CODEC_ID_AV1:
			// Main includes both 8 and 10 bits. Check the pixel format above too.
			if (params.profile != AV_PROFILE_AV1_MAIN)
				return nullptr;
			mime = "video/av01";
			name = "av1_mediacodec";
			break;
		default:
			return nullptr;
		}
		return cc::JniHelper::callStaticBooleanMethod("org.cocos.lib.CocosSystemInfo",
			"hasHardwareVideoDecoder", mime, params.width, params.height) ? name : nullptr;
	}

	bool configure(Reader& reader, AVCodecContext* context, const AVCodecParameters& params)
	{
		reader.streamColor = VideoColor::fromStream(params);
		reader.width = params.width;
		reader.height = params.height;
		// Resolve once for the reader and both workers. Pending codec output
		// and in-flight GPU draws need separate headroom beyond these slots.
		reader.capacity = queueDepth(params.width, params.height, reader.requestedDepth);
		if (!reader.capacity)
			return false;
		// The second VP9 Surface must support the same queue depth even
		// when the player explicitly overrides the resolution-based default.
		if (params.codec_id == AV_CODEC_ID_VP9)
			context->extra_hw_frames = reader.capacity;
		uint64_t usage = AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE;
		// Sample-only VP9 buffers on the K50 lose the bottom-right tile
		// at 3840x2160, including on opaque streams. Request a layout
		// compatible with video consumers. No encoder or CPU mapping is used.
		if (params.codec_id == AV_CODEC_ID_VP9)
			usage |= AHARDWAREBUFFER_USAGE_VIDEO_ENCODE;
		if (make(params.width, params.height, AIMAGE_FORMAT_PRIVATE, usage,
			reader.capacity + 6, &reader.handle) != AMEDIA_OK)
			return false;

		AImageReader_BufferRemovedListener listener{reader.pool.get(),
			[](void* data, AImageReader*, AHardwareBuffer*) {
				// No Vulkan work on the reader's callback thread.
				static_cast<PoolState*>(data)->epoch.fetch_add(1);
			}};
		if (listen(reader.handle, &listener) != AMEDIA_OK)
			return false;
		ANativeWindow* window = nullptr;
		if (AImageReader_getWindow(reader.handle, &window) != AMEDIA_OK || !window)
			return false;
		auto ref = av_hwdevice_ctx_alloc(AV_HWDEVICE_TYPE_MEDIACODEC);
		if (!ref)
			return false;
		auto device = reinterpret_cast<AVHWDeviceContext*>(ref->data);
		static_cast<AVMediaCodecDeviceContext*>(device->hwctx)->native_window = window;
		if (av_hwdevice_ctx_init(ref) < 0 || av_opt_set_int(context->priv_data, "ndk_codec", 1, 0) < 0)
		{
			av_buffer_unref(&ref);
			return false;
		}
		context->hw_device_ctx = ref;
		context->get_format = [](AVCodecContext*, const AVPixelFormat* choices)
		{
			for (; *choices != AV_PIX_FMT_NONE; ++choices)
				if (*choices == AV_PIX_FMT_MEDIACODEC)
					return *choices;
			return AV_PIX_FMT_NONE;
		};
		return true;
	}

	static Acquire acquirePlane(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational timeBase, const std::atomic<bool>& stop, std::shared_ptr<Image>& result)
	{
		// One Surface release per frame. An AV worker can continue feeding PCM
		// between polls without re-releasing the codec output or changing PTS.
		if (stop || frame.format != AV_PIX_FMT_MEDIACODEC || !frame.data[3] || frame.pts == AV_NOPTS_VALUE)
			return Acquire::Failed;
		if (!result)
		{
			if (reader->outstanding)
				return Acquire::Failed;
			result = std::make_shared<Image>();
			result->reader = reader;
			result->color = reader->streamColor.resolve(frame);
			result->pool = reader->pool;
			result->epoch = reader->pool->epoch.load();
			// A lost release must not exhaust the entire playback queue.
			// Keep the longer startup allowance for the first picture.
			result->deadline = std::chrono::steady_clock::now() +
				std::chrono::milliseconds(reader->warmed ? 100 : 2000);
			auto buffer = reinterpret_cast<AVMediaCodecBuffer*>(frame.data[3]);
			reader->outstanding = true;
			if (av_mediacodec_release_buffer(buffer, 1) < 0)
				return Acquire::Failed;
		}
		// A suspended worker can resume past its deadline with a ready image.
		// Only time out if the nonblocking attempt still needs to wait.
		const auto pending = [&]() {
			if (std::chrono::steady_clock::now() < result->deadline)
				return Acquire::Waiting;
			VERRO("ImageReader timed out waiting for a video frame");
			return Acquire::Failed;
		};
		if (!result->image)
		{
			int fence = -1;
			AImage* image = nullptr;
			const auto status = next(reader->handle, &image, &fence);
			if (status == AMEDIA_IMGREADER_NO_BUFFER_AVAILABLE || status == AMEDIA_IMGREADER_MAX_IMAGES_ACQUIRED)
				return pending();
			if (status != AMEDIA_OK || !image)
			{
				VERRO("ImageReader acquire failed %d", status);
				return Acquire::Failed;
			}
			result->image = image;
			result->acquireFence = fence;
		}
		if (result->acquireFence >= 0)
		{
			pollfd request{result->acquireFence, POLLIN, 0};
			const int status = poll(&request, 1, 0);
			if (!status || (status < 0 && errno == EINTR))
				return pending();
			if (status < 0 || !(request.revents & POLLIN))
				return Acquire::Failed;
			close(result->acquireFence);
			result->acquireFence = -1;
		}
		AImageCropRect crop{};
		const auto us = av_rescale_q(frame.pts, timeBase, AV_TIME_BASE_Q);
		if (us < INT64_MIN / 1000 || us > INT64_MAX / 1000) return Acquire::Failed;
		const auto expected = us * 1000;
		if (AImage_getTimestamp(result->image, &result->timestamp) != AMEDIA_OK ||
			result->timestamp != expected || AImage_getCropRect(result->image, &crop) != AMEDIA_OK ||
			getBuffer(result->image, &result->buffer) != AMEDIA_OK || !result->buffer)
		{
			VERRO("ImageReader mismatch expected %lld got %lld", (long long)expected, (long long)result->timestamp);
			return Acquire::Failed;
		}
		AHardwareBuffer_Desc desc{};
		describe(result->buffer, &desc);
		// The codec may allocate aligned rows beyond the visible picture.
		// Import the entire buffer, but require an exact, in-bounds crop.
		if (desc.layers != 1 || frame.width != reader->width || frame.height != reader->height ||
			crop.left < 0 || crop.top < 0 || crop.right <= crop.left || crop.bottom <= crop.top ||
			static_cast<uint32_t>(crop.right) > desc.width || static_cast<uint32_t>(crop.bottom) > desc.height ||
			crop.right - crop.left != frame.width || crop.bottom - crop.top != frame.height)
		{
			VERRO("ImageReader frame %dx%d, buffer %ux%u, invalid crop [%d,%d,%d,%d]",
				frame.width, frame.height, desc.width, desc.height, crop.left, crop.top, crop.right, crop.bottom);
			return Acquire::Failed;
		}
		result->hasId = getId && getId(result->buffer, &result->id) == 0;
		result->width = desc.width;
		result->height = desc.height;
		result->left = crop.left;
		result->top = crop.top;
		result->format = desc.format;
		if (!reader->warmed)
			VINFO("Surface %dx%d: AHB %ux%u, format=%u, stride=%u, usage=%llx",
				frame.width, frame.height, desc.width, desc.height, desc.format, desc.stride,
				(unsigned long long)desc.usage);
		reader->warmed = true;
		reader->outstanding = false;
		return Acquire::Ready;
	}

	Acquire tryAcquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational timeBase, const std::atomic<bool>& stop, std::shared_ptr<Image>& result)
	{
		const auto* mask = Vp9Surfaces::mask(frame);
		const auto color = result && result->buffer ? Acquire::Ready :
			acquirePlane(reader, frame, timeBase, stop, result);
		if (!mask || color == Acquire::Failed) return color;
		const auto alpha = result->mask && result->mask->buffer ? Acquire::Ready :
			acquirePlane(mask->reader, *mask->frame, timeBase, stop, result->mask);
		if (alpha == Acquire::Failed) return alpha;
		if (alpha == Acquire::Waiting || color == Acquire::Waiting) return Acquire::Waiting;
		// One Sprite UV rectangle must address exactly the same visible grid.
		auto& plane = *result->mask;
		if (plane.timestamp != result->timestamp || plane.width != result->width ||
			plane.height != result->height || plane.left != result->left || plane.top != result->top)
			return Acquire::Failed;
		plane.coverage = true;
		return Acquire::Ready;
	}

	std::shared_ptr<Image> acquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational timeBase, const std::atomic<bool>& stop)
	{
		std::shared_ptr<Image> result;
		for (;;)
		{
			const auto status = tryAcquire(reader, frame, timeBase, stop, result);
			if (status == Acquire::Ready)
				return result;
			if (status == Acquire::Failed)
				return {};
			std::this_thread::sleep_for(std::chrono::microseconds(300));
		}
	}
}
