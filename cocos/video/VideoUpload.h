#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>

namespace cc::backend { class TextureBackend; }

namespace video::upload
{
	struct Buffer;
	struct Pool;

	// Vulkan thread. Tear down only after draining the queue.
	void initialize();
	void retire();
	void shutdown();

	// One producer per pool. A write lock covers conversion, never decoding,
	// audio processing, or waiting for another frame.
	inline constexpr size_t frameBudget = 64 * 1024 * 1024;
	std::shared_ptr<Pool> create(size_t bytes, size_t heapSlots, size_t budget = frameBudget);
	struct Write
	{
		std::unique_lock<std::mutex> lock;
		uint8_t* pixels = nullptr;
		size_t allocated = 0;
	};
	Write acquire(const std::shared_ptr<Pool>& pool, std::shared_ptr<Buffer>& buffer);

	// Main thread. A retained buffer is immutable until its last reader exits.
	const uint8_t* pixels(const Buffer& buffer);
	bool publish(cc::backend::TextureBackend* texture, const std::shared_ptr<Buffer>& buffer,
		uint32_t width, uint32_t height);
}
