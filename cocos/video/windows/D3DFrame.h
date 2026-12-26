#pragma once
#include "video/NativeOutput.h"
#include "video/VideoColor.h"
#include <atomic>
#include <memory>

struct AVBufferRef;
struct AVCodecContext;
struct AVRational;
namespace cc::backend { class TextureBackend; }

namespace video::d3d
{
	struct Surface;
	struct Reader;
	struct Image
	{
		std::shared_ptr<Reader> pool;
		std::shared_ptr<AVFrame> frame;
		VideoColor color;
		bool readback = false;
		bool hardwareDecoded = false;
	};

	struct Reader
	{
		~Reader();
		AVBufferRef* device = nullptr;
		std::shared_ptr<Surface> surface;
		bool vp9Alpha = false;
		VideoConverter converter;
		VideoColor color;
		std::atomic<bool> failed{false};
		int depth = 0;
		int width = 0, height = 0;
	};

	// Synchronous FFmpeg output carries this private marker through the queue.
	inline uint8_t transferred;
	bool isDecoderFrame(const AVFrame& frame, const AVBufferRef* device);
	bool safeSize(const AVBufferRef* device, int codec, int width, int height);
	const char* decoderName(const AVCodecParameters& params);
	std::shared_ptr<Reader> makeReader(int requestedDepth);
	int queueCapacity(const std::shared_ptr<Reader>& reader);
	bool usesReadback(const std::shared_ptr<Reader>& reader);
	bool configure(Reader& reader, AVCodecContext* context, const AVCodecParameters& params);
	enum class Acquire { Waiting, Ready, Failed };
	Acquire tryAcquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational timeBase, const std::atomic<bool>& stop, std::shared_ptr<Image>& pending);
	std::shared_ptr<Image> acquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational timeBase, const std::atomic<bool>& stop);
	bool readback(Image& image, uint8_t* rgba);
	bool publish(cc::backend::TextureBackend* texture, const std::shared_ptr<Image>& image);
}
