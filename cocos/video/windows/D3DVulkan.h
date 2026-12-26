#pragma once
#include <memory>

struct AVBufferRef;
namespace video::d3d
{
	struct Surface;
	std::shared_ptr<Surface> createSurface(const AVBufferRef* device, int width, int height, bool tenBit, bool alpha);
}

#if defined(CC_USE_VULKAN)
#include "gfx-vulkan/volk.h"
#include <vector>
namespace cc::gfx { class CCVKDevice; struct CCVKGPUTexture; }

namespace video::d3d
{
	void initialize(VkPhysicalDevice physical, VkDevice device);
	void shutdown();
	void forget(cc::gfx::CCVKGPUTexture* texture);

	// Own all arrays referenced by pNext until vkQueueSubmit returns.
	struct Submission
	{
		VkWin32KeyedMutexAcquireReleaseInfoKHR sync{VK_STRUCTURE_TYPE_WIN32_KEYED_MUTEX_ACQUIRE_RELEASE_INFO_KHR};
		std::vector<VkDeviceMemory> memory;
		std::vector<uint64_t> acquire, release;
		std::vector<uint32_t> timeouts;
		void prepare(cc::gfx::CCVKDevice* device, uint32_t family);
		void attach(VkSubmitInfo& info);
		void submitted(VkResult result);
	};
}
#endif
