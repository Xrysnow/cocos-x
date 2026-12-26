#pragma once
#include <cstdint>
extern "C"
{
#include <libavutil/pixfmt.h>
}

struct AVCodecParameters;
struct AVFrame;
struct SwsContext;

namespace video
{
	// Matrix coefficients and quantization range are independent metadata.
	// This does not perform transfer-function conversion or HDR tone mapping.
	struct VideoColor
	{
		AVColorSpace matrix = AVCOL_SPC_UNSPECIFIED;
		AVColorRange range = AVCOL_RANGE_UNSPECIFIED;

		static VideoColor fromStream(const AVCodecParameters& stream);
		VideoColor resolve(const AVFrame& frame) const;
		bool operator==(const VideoColor&) const = default;
	};

	// Per decoder. Rebuild only when the source, destination or color changes.
	class VideoConverter
	{
	public:
		VideoConverter() = default;
		~VideoConverter();
		VideoConverter(const VideoConverter&) = delete;
		VideoConverter& operator=(const VideoConverter&) = delete;

		void reset();
		bool convert(const AVFrame& frame, const AVCodecParameters& stream,
			int width, int height, AVPixelFormat format, int flags,
			uint8_t* const* data, const int* strides);

	private:
		struct Settings
		{
			int sourceWidth, sourceHeight, sourceFormat;
			int width, height, flags;
			AVPixelFormat format;
			VideoColor color;
			bool operator==(const Settings&) const = default;
		};
		Settings settings{};
		SwsContext* context = nullptr;
		SwsContext* alphaScale = nullptr;
		AVFrame* scaledAlpha = nullptr;
	};
}
