#include "D3DFrame.h"
#include "video/ffmpeg/FFPointer.h"
#include <d3d11.h>
#include <wrl/client.h>
extern "C"
{
#include <libavutil/hwcontext_d3d11va.h>
}
#include "D3DVulkan.h"

namespace video::d3d
{
	using Microsoft::WRL::ComPtr;

	static AVD3D11VADeviceContext* context(const AVBufferRef* ref)
	{
		const auto* hw = ref ? reinterpret_cast<const AVHWDeviceContext*>(ref->data) : nullptr;
		return hw && hw->type == AV_HWDEVICE_TYPE_D3D11VA ?
			static_cast<AVD3D11VADeviceContext*>(hw->hwctx) : nullptr;
	}

	bool safeSize(const AVBufferRef* device, int codec, int width, int height)
	{
		if (codec != AV_CODEC_ID_H264 || width <= 4080 || height <= 4080)
			return true;
		// A 256 x 256 macroblock grid can return successful but corrupt
		// pictures on the tested AMD Radeon 1002:13c0. Do not treat a decoder profile as proof of output.
		const auto* ctx = context(device);
		ComPtr<IDXGIDevice> dxgi;
		ComPtr<IDXGIAdapter> adapter;
		DXGI_ADAPTER_DESC desc{};
		return ctx && SUCCEEDED(ctx->device->QueryInterface(IID_PPV_ARGS(&dxgi))) &&
			SUCCEEDED(dxgi->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&desc)) &&
			!(desc.VendorId == 0x1002 && desc.DeviceId == 0x13c0);
	}

	bool isDecoderFrame(const AVFrame& frame, const AVBufferRef* device)
	{
		const auto* ctx = context(device);
		if (!ctx || frame.format != AV_PIX_FMT_D3D11 || !frame.data[0] || !frame.hw_frames_ctx ||
			frame.flags & AV_FRAME_FLAG_CORRUPT || frame.decode_error_flags)
			return false;
		const auto* frames = reinterpret_cast<const AVHWFramesContext*>(frame.hw_frames_ctx->data);
		if (frames->device_ctx != reinterpret_cast<const AVHWDeviceContext*>(device->data))
			return false;
		auto* texture = reinterpret_cast<ID3D11Texture2D*>(frame.data[0]);
		ComPtr<ID3D11Device> owner;
		texture->GetDevice(&owner);
		D3D11_TEXTURE2D_DESC desc{};
		texture->GetDesc(&desc);
		return owner.Get() == ctx->device && (desc.BindFlags & D3D11_BIND_DECODER) &&
			reinterpret_cast<uintptr_t>(frame.data[1]) < desc.ArraySize &&
			static_cast<UINT>(frame.width) <= desc.Width && static_cast<UINT>(frame.height) <= desc.Height;
	}

	const char* decoderName(const AVCodecParameters& p)
	{
		if (p.width <= 0 || p.height <= 0 || p.width > 8192 || p.height > 8192)
			return nullptr;
		switch (p.format)
		{
		case AV_PIX_FMT_YUV420P: case AV_PIX_FMT_YUVJ420P: case AV_PIX_FMT_NV12: break;
		case AV_PIX_FMT_YUV420P10LE: case AV_PIX_FMT_P010LE:
			if (p.codec_id == AV_CODEC_ID_H264) return nullptr;
			break;
		default: return nullptr;
		}
		switch (p.codec_id)
		{
		case AV_CODEC_ID_H264: return p.width <= 4096 && p.height <= 4096 ? "h264" : nullptr;
		case AV_CODEC_ID_HEVC: return "hevc";
		case AV_CODEC_ID_VP9: return "vp9";
		case AV_CODEC_ID_AV1: return "av1";
		default: return nullptr;
		}
	}

	Reader::~Reader()
	{
		av_buffer_unref(&device);
	}

	std::shared_ptr<Reader> makeReader(int requestedDepth)
	{
		auto reader = std::make_shared<Reader>();
		reader->depth = requestedDepth;
		return reader;
	}

	int queueCapacity(const std::shared_ptr<Reader>& reader)
	{
		return reader ? reader->depth : 0;
	}

	bool usesReadback(const std::shared_ptr<Reader>& reader)
	{
		return reader && !reader->surface;
	}

	bool configure(Reader& reader, AVCodecContext* codec, const AVCodecParameters& params)
	{
		reader.width = params.width;
		reader.height = params.height;
		reader.depth = nativeQueueDepth(params.width, params.height, reader.depth);
		if (!reader.depth || av_hwdevice_ctx_create(&reader.device, AV_HWDEVICE_TYPE_D3D11VA,
			nullptr, nullptr, 0) < 0 || !safeSize(reader.device, params.codec_id, params.width, params.height))
			return false;
		codec->hw_device_ctx = av_buffer_ref(reader.device);
		if (!codec->hw_device_ctx) return false;
		codec->get_format = [](AVCodecContext*, const AVPixelFormat* formats) {
			for (; *formats != AV_PIX_FMT_NONE; ++formats)
				if (*formats == AV_PIX_FMT_D3D11) return *formats;
			return AV_PIX_FMT_NONE;
		};
		codec->thread_count = 1;
		reader.color = VideoColor::fromStream(params);
		const auto matrix = reader.color.matrix;
		if ((matrix == AVCOL_SPC_UNSPECIFIED || matrix == AVCOL_SPC_BT709 ||
			matrix == AVCOL_SPC_BT470BG || matrix == AVCOL_SPC_SMPTE170M) &&
			params.color_trc != AVCOL_TRC_SMPTE2084 && params.color_trc != AVCOL_TRC_ARIB_STD_B67 &&
			(params.field_order == AV_FIELD_UNKNOWN || params.field_order == AV_FIELD_PROGRESSIVE))
			reader.surface = createSurface(reader.device, params.width, params.height,
				params.format == AV_PIX_FMT_YUV420P10LE || params.format == AV_PIX_FMT_P010LE, reader.vp9Alpha);
		// FFmpeg already reserves working pictures. At 8192 square, adding five
		// P010 slices to HEVC's default pool exceeds a 4 GiB array.
		if (reader.surface && reader.depth > 2) codec->extra_hw_frames = reader.depth - 2;
		return true;
	}

	std::shared_ptr<Image> acquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational, const std::atomic<bool>& stop)
	{
		if (stop || !reader || frame.width != reader->width || frame.height != reader->height ||
			!isDecoderFrame(frame, reader->device)) return {};
		auto image = std::make_shared<Image>();
		image->pool = reader;
		image->frame.reset(av_frame_clone(&frame), [](AVFrame* f) { av_frame_free(&f); });
		if (!image->frame) return {};
		image->color = reader->color.resolve(frame);
		image->hardwareDecoded = true;
		image->readback = usesReadback(reader);
		return image;
	}

	Acquire tryAcquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational timeBase, const std::atomic<bool>& stop, std::shared_ptr<Image>& pending)
	{
		pending = acquire(reader, frame, timeBase, stop);
		return pending ? Acquire::Ready : Acquire::Failed;
	}

	bool readback(Image& image, uint8_t* rgba)
	{
		auto cpu = ffmpeg::newFramePtr();
		if (!cpu || !rgba || av_hwframe_transfer_data(cpu.get(), image.frame.get(), 0) < 0 ||
			av_frame_copy_props(cpu.get(), image.frame.get()) < 0) return false;
		image.frame.reset();
		auto& reader = *image.pool;
		AVCodecParameters stream{};
		stream.color_space = image.color.matrix;
		stream.color_range = image.color.range;
		uint8_t* planes[] = {rgba, nullptr, nullptr, nullptr};
		const int stride[] = {reader.width * 4, 0, 0, 0};
		return reader.converter.convert(*cpu, stream, reader.width, reader.height,
			AV_PIX_FMT_RGBA, SWS_FAST_BILINEAR, planes, stride);
	}
}
