#pragma once
#include "video/NativeOutput.h"
#include "video/VideoCommon.h"
#include <vector>

namespace ffmpeg
{
	class Hardware
	{
		static AVPixelFormat getFormat(AVCodecContext* ctx, const AVPixelFormat* pix_fmts);
	public:
#if CC_VIDEO_LINUX_READBACK
		// Only tagged after a successful download from the selected device.
		static inline uint8_t transferred;
		// A decoder can reuse its own staging area when no frame still references it.
		static int download(AVCodecContext& context, AVFrame& frame, bool& preferMap, AVFrame* scratch = nullptr);
#endif
		static std::vector<AVHWDeviceType> getDeviceTypes();
		static bool isSupported(const AVCodec* codec);
		static bool isSupported(const AVCodec* codec, AVHWDeviceType type);
		static std::vector<AVHWDeviceType> getSupportedDeviceTypes(const AVCodec* codec);
		static std::vector<const AVCodecHWConfig*> getConfigs(const AVCodec* codec);
		// call before avcodec_open2
		static AVBufferRef* createDeviceContext(AVCodecContext* codecCtx, const AVCodecHWConfig* config);
		static AVPixelFormat getHardwareFormat(const AVCodecHWConfig* config);
		static std::vector<AVPixelFormat> getSoftwareFormats(AVBufferRef* deviceCtx);
	};
}
