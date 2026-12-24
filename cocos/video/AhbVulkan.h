#pragma once
#include "gfx-vulkan/VKGPUObjects.h"

namespace cc::gfx { class CCVKDevice; }
namespace cc::gfx::videoSprite
{
	void initialize(bool enabled);
	void shutdown();
	void forget(const CCVKGPUTexture* texture);
	enum class Binding { Ordinary, Video, Failed };
	Binding bind(VkCommandBuffer cmd, const CCVKGPUPipelineState* pipeline,
		const ccstd::vector<ConstPtr<CCVKGPUDescriptorSet>>& sets,
		const ccstd::vector<VkDescriptorSet>& handles, const ccstd::vector<uint32_t>& offsets);
	void prepareSubmit(CCVKDevice* device, uint32_t family);
	void submitted(CCVKDevice* device, VkResult status);
}
