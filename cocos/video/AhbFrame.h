#pragma once
#include "VideoAsync.h"
#include "VideoColor.h"
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <memory>
#include <cstdint>

struct AHardwareBuffer;
struct AImage;
struct AVCodecContext;
struct AVCodecParameters;
struct AVFrame;
struct AVRational;

namespace cc::backend { class TextureBackend; }

namespace video::ahb
{
	struct Reader;
	// Enough lead for a mid-GOP restart at 1080p30. The current picture
	// occupies one slot too, so round fractional capacity up (five slots at
	// UHD, four available for lookahead). These are native, not RGBA slots.
	constexpr int maxQueuedImages = PlaybackOptions::maxQueueDepth;
	constexpr int queueDepth(std::size_t width, std::size_t height, int requested = 0)
	{
		constexpr std::size_t pixels = 1920u * 1080u * maxQueuedImages;
		if (!width || !height || !PlaybackOptions::validQueueDepth(requested))
			return 0;
		if (requested)
			return requested;
		return static_cast<int>(std::clamp<std::size_t>(1 + (pixels - 1) / width / height, 2, maxQueuedImages));
	}
	struct PoolState
	{
		std::atomic<uint64_t> epoch{0};
		std::atomic<bool> failed{false};
		// Stop scheduling new bindings. Drain only prewritten pictures.
		std::atomic<bool> draining{false};
	};
	struct Image final
	{
		std::shared_ptr<Reader> reader;
		AImage* image = nullptr;
		AHardwareBuffer* buffer = nullptr; // borrowed until AImage_delete
		std::shared_ptr<PoolState> pool;
		VideoColor color;
		uint64_t epoch = 0;
		uint64_t id = 0;
		bool hasId = false;
		bool importQueued = false; // main thread only
		std::atomic<bool> importFailed{false};
		std::atomic<bool> bindingReady{false};
		// A pending Surface release belongs to one decoding worker until ready.
		std::chrono::steady_clock::time_point deadline;
		int acquireFence = -1;
		int64_t timestamp = 0;
		// Vulkan imports the physical extent. The visible picture starts at
		// (left, top) and has the fixed dimensions of the video stream.
		uint32_t width = 0, height = 0;
		uint32_t left = 0, top = 0;
		uint32_t format = 0;
		Image() = default;
		Image(const Image&) = delete;
		Image& operator=(const Image&) = delete;
		~Image();
	};

	const char* decoderName(const AVCodecParameters& params);
	std::shared_ptr<Reader> makeReader(int requestedDepth);
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
	int queueCapacity(const std::shared_ptr<Reader>& reader);
#else
	inline int queueCapacity(const std::shared_ptr<Reader>&) { return 0; }
#endif
	bool configure(Reader& reader, AVCodecContext* context, const AVCodecParameters& params);
	enum class Acquire { Waiting, Ready, Failed };
	Acquire tryAcquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational timeBase, const std::atomic<bool>& stop, std::shared_ptr<Image>& pending);
	std::shared_ptr<Image> acquire(const std::shared_ptr<Reader>& reader, AVFrame& frame,
		AVRational timeBase, const std::atomic<bool>& stop);
	void prefetch(std::shared_ptr<Image> frame);
	bool publish(cc::backend::TextureBackend* texture, std::shared_ptr<Image> frame);
	bool available();
}
