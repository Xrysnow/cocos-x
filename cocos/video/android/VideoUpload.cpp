#include "VideoUpload.h"
#include "gfx-vulkan/VKCommands.h"
#include "gfx-vulkan/VKDevice.h"
#include "gfx-vulkan/VKTexture.h"
#include "gfx-agent/DeviceAgent.h"
#include "base/threading/MessageQueue.h"
#include "renderer/backend/gfx/TextureGFX.h"
#include <algorithm>
#include <atomic>
#include <vector>

namespace video::upload
{
	using namespace cc;

	struct Buffer
	{
		VkBuffer handle{};
		VmaAllocation allocation{};
		std::atomic<uint8_t*> mapped{nullptr};
		std::atomic<bool> busy{false};
	};

	struct Pool
	{
		Pool(VmaAllocator allocator, size_t bytes, size_t limit)
			: allocator(allocator), bytes(bytes), slots(limit) {}

		bool allocate(Buffer& slot)
		{
			VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
			info.size = bytes;
			info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
			VmaAllocationCreateInfo alloc{};
			alloc.usage = VMA_MEMORY_USAGE_CPU_ONLY;
			alloc.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;
			alloc.requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
			VmaAllocationInfo mapping{};
			if (vmaCreateBuffer(allocator, &info, &alloc, &slot.handle, &slot.allocation, &mapping) != VK_SUCCESS)
				return false;
			if (!mapping.pMappedData)
			{
				vmaDestroyBuffer(allocator, slot.handle, slot.allocation);
				slot.handle = VK_NULL_HANDLE;
				return false;
			}
			slot.mapped = static_cast<uint8_t*>(mapping.pMappedData);
			return true;
		}

		void destroy()
		{
			// A closing player can still be inside sws_scale on the worker.
			std::lock_guard lock(writer);
			for (auto& slot : slots)
			{
				if (slot.mapped.exchange(nullptr))
					vmaDestroyBuffer(allocator, slot.handle, slot.allocation);
				slot.handle = VK_NULL_HANDLE;
			}
			allocator = VK_NULL_HANDLE;
		}

		std::mutex writer;
		VmaAllocator allocator;
		const size_t bytes;
		std::vector<Buffer> slots;
		bool exhausted = false;
	};

	namespace
	{
		// Only this registry owns pools independently of the decoder and its
		// live leases. No weak handles can reacquire a retired pool.
		std::mutex registry;
		VmaAllocator active{};
		std::vector<std::shared_ptr<Pool>> pools;

		void retireUnused()
		{
			std::erase_if(pools, [](const auto& pool) {
				if (pool.use_count() != 1) return false;
				pool->destroy();
				return true;
			});
		}

		void record(const gfx::CCVKTexture* target, const std::shared_ptr<Buffer>& buffer)
		{
			auto* device = gfx::CCVKDevice::getInstance();
			auto* texture = target->gpuTexture();
			// This bin is drained only after this back buffer's fences signal.
			device->gpuRecycleBin()->retain(buffer);
			device->gpuTransportHub()->checkIn([&](const gfx::CCVKGPUCommandBuffer* cmd) {
				gfx::BufferTextureCopy region;
				region.texExtent.width = texture->width;
				region.texExtent.height = texture->height;
				gfx::cmdFuncCCVKCopyBuffersToTexture(device, nullptr, texture, &region, 1, cmd, buffer->handle);
			});
		}
	}

	void initialize()
	{
		std::lock_guard lock(registry);
		active = gfx::CCVKDevice::getInstance()->gpuDevice()->memoryAllocator;
	}

	void retire()
	{
		std::lock_guard lock(registry);
		retireUnused();
	}

	void shutdown()
	{
		std::lock_guard lock(registry);
		active = VK_NULL_HANDLE;
		for (const auto& pool : pools)
			pool->destroy();
		pools.clear();
	}

	std::shared_ptr<Pool> create(size_t bytes, size_t heapSlots, size_t budget)
	{
		// Reserve heap space for every logical frame, even under backpressure.
		// Allow two more mapped frames to cover GPU reads in flight.
		if (!bytes || !heapSlots || budget / bytes / 2 < heapSlots) return {};
		const size_t limit = std::min(budget / bytes - heapSlots, heapSlots + 2);
		std::lock_guard lock(registry);
		if (!active) return {};
		// Prefetch and close can both occur without a single present.
		retireUnused();
		return pools.emplace_back(std::make_shared<Pool>(active, bytes, limit));
	}

	Write acquire(const std::shared_ptr<Pool>& pool, std::shared_ptr<Buffer>& buffer)
	{
		if (!pool) return {};
		Write write{std::unique_lock(pool->writer)};
		if (!pool->allocator) return {};
		for (auto& slot : pool->slots)
		{
			if (slot.busy.load(std::memory_order_acquire)) continue;
			if (!slot.handle)
			{
				// VMA is internally synchronized. No access to the device's
				// transient staging allocator or command pools on the worker.
				if (pool->exhausted || !pool->allocate(slot))
				{
					pool->exhausted = true;
					return {};
				}
				write.allocated = pool->bytes;
			}
			slot.busy = true;
			buffer = std::shared_ptr<Buffer>(&slot, [pool](Buffer* b) {
				b->busy.store(false, std::memory_order_release);
			});
			write.pixels = slot.mapped.load();
			return write;
		}
		return {};
	}

	const uint8_t* pixels(const Buffer& buffer)
	{
		return buffer.mapped.load();
	}

	bool publish(backend::TextureBackend* texture, const std::shared_ptr<Buffer>& buffer,
		uint32_t width, uint32_t height)
	{
		if (!texture || !buffer || !pixels(*buffer)) return false;
		auto* key = static_cast<backend::Texture2DGFX*>(texture)->prepareForUpload();
		if (!key || key->getWidth() != width || key->getHeight() != height ||
			key->getFormat() != gfx::Format::RGBA8 ||
			!gfx::hasFlag(key->getInfo().usage, gfx::TextureUsageBit::TRANSFER_DST))
			return false;
		auto* token = static_cast<const gfx::CCVKTexture*>(key->getRaw());
		if (auto* agent = gfx::DeviceAgent::getInstance())
		{
			ENQUEUE_MESSAGE_2(agent->getMessageQueue(), UploadVideoFrame,
				target, token, source, buffer, {
					record(target, source);
				});
		}
		else
			record(token, buffer);
		return true;
	}
}
