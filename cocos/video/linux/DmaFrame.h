#pragma once
#include "video/VideoColor.h"
#include <memory>

struct AVCodecContext;
namespace cc::backend { class TextureBackend; }

namespace video::native
{
	struct Surface;
	struct Image
	{
		std::shared_ptr<Surface> surface;
		std::shared_ptr<AVFrame> mapping;
		std::shared_ptr<AVFrame> alphaMapping;
		VideoColor color;
		bool tenBit = false;
	};

	bool canShare(const AVCodecContext& codec);
	std::shared_ptr<Image> importFrame(const AVCodecContext& codec, const AVFrame& frame,
		const AVCodecParameters& stream);
	bool publish(cc::backend::TextureBackend* y, cc::backend::TextureBackend* uv,
		const std::shared_ptr<Image>& image, cc::backend::TextureBackend* alpha = nullptr);
}
