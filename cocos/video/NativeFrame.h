#pragma once
#include "NativeOutput.h"
#if defined(__APPLE__) && defined(CC_USE_METAL) && CC_ENABLE_VIDEO_TEXTURE
#include "VideoColor.h"
#include <atomic>
#include <memory>

struct AVCodecContext;
struct AVCodecParameters;
struct AVFrame;
struct AVRational;
namespace cc::backend { class TextureBackend; }

namespace video::vt
{
	struct Picture;
	struct PoolState
	{
		std::atomic<bool> failed{false};
	};
	struct Image
	{
		std::shared_ptr<PoolState> pool;
		std::shared_ptr<Picture> picture;
		VideoColor color;
		uint32_t width = 0, height = 0;
		bool tenBit = false;
		bool hardwareDecoded = false;
	};

	const char* decoderName(const AVCodecParameters& params);
	std::shared_ptr<Reader> makeReader(int requestedDepth);
	int queueCapacity(const std::shared_ptr<Reader>& reader);
	bool configure(Reader& reader, AVCodecContext* context, const AVCodecParameters& params);
	enum class Acquire { Waiting, Ready, Failed };
	Acquire tryAcquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational timeBase, const std::atomic<bool>& stop, std::shared_ptr<Image>& pending);
	std::shared_ptr<Image> acquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational timeBase, const std::atomic<bool>& stop);
	bool publish(cc::backend::TextureBackend* y, cc::backend::TextureBackend* uv,
		const std::shared_ptr<Image>& image);
}
#else
#include "AhbFrame.h"
#endif
