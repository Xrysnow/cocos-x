#pragma once
#include "video/NativeOutput.h"
#if CC_VIDEO_DMABUF
#include "gfx-vulkan/VKGPUObjects.h"

namespace cc::gfx { class CCVKDevice; struct CCVKGPUTexture; }
namespace video::native
{
	void initialize(VkPhysicalDevice physical, VkDevice device);
	void shutdown();
	void forget(cc::gfx::CCVKGPUTexture* texture);
	void prepareSubmit(cc::gfx::CCVKDevice* device, uint32_t family);
}
#endif
