#include "AhbFrame.h"
#include "AhbVulkan.h"
#include "gfx-vulkan/VKDevice.h"
#include "gfx-vulkan/VKTexture.h"
#include "gfx-agent/DeviceAgent.h"
#include "base/threading/MessageQueue.h"
#include "renderer/backend/gfx/TextureGFX.h"
#include <algorithm>
#include <bit>
#include <unordered_map>
#include <vector>

namespace cc::gfx
{
VkResult createSpriteCompatiblePipeline(CCVKDevice*, const CCVKGPUPipelineState*, VkPipelineLayout, VkPipeline*);
}

namespace cc::gfx::videoSprite
{
namespace
{
using Picture = std::shared_ptr<video::ahb::Image>;
std::atomic<bool> enabled{false};
VkDevice device = VK_NULL_HANDLE;

struct Conversion
{
	VkSamplerYcbcrConversion yuv{};
	VkSampler sampler{};
	VkAndroidHardwareBufferFormatPropertiesANDROID format{};
	~Conversion()
	{
		if (sampler) vkDestroySampler(device, sampler, nullptr);
		if (yuv) vkDestroySamplerYcbcrConversion(device, yuv, nullptr);
	}

	bool create(VkAndroidHardwareBufferFormatPropertiesANDROID f)
	{
		format = f;
		format.pNext = nullptr;
		VkExternalFormatANDROID ext{VK_STRUCTURE_TYPE_EXTERNAL_FORMAT_ANDROID};
		ext.externalFormat = f.externalFormat;
		VkSamplerYcbcrConversionCreateInfo info{VK_STRUCTURE_TYPE_SAMPLER_YCBCR_CONVERSION_CREATE_INFO};
		info.pNext = &ext;
		info.format = VK_FORMAT_UNDEFINED;
		info.ycbcrModel = f.suggestedYcbcrModel;
		info.ycbcrRange = f.suggestedYcbcrRange;
		info.components = f.samplerYcbcrConversionComponents;
		info.xChromaOffset = f.suggestedXChromaOffset;
		info.yChromaOffset = f.suggestedYChromaOffset;
		info.chromaFilter = VK_FILTER_NEAREST;
		if (vkCreateSamplerYcbcrConversion(device, &info, nullptr, &yuv) != VK_SUCCESS)
			return false;

		VkSamplerYcbcrConversionInfo conversion{VK_STRUCTURE_TYPE_SAMPLER_YCBCR_CONVERSION_INFO};
		conversion.conversion = yuv;
		VkSamplerCreateInfo sample{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
		sample.pNext = &conversion;
		sample.minFilter = sample.magFilter = VK_FILTER_NEAREST;
		sample.addressModeU = sample.addressModeV = sample.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		return vkCreateSampler(device, &sample, nullptr, &sampler) == VK_SUCCESS;
	}
	bool matches(const VkAndroidHardwareBufferFormatPropertiesANDROID& f) const
	{
		return format.externalFormat == f.externalFormat && format.suggestedYcbcrModel == f.suggestedYcbcrModel &&
			format.suggestedYcbcrRange == f.suggestedYcbcrRange && format.suggestedXChromaOffset == f.suggestedXChromaOffset &&
			format.suggestedYChromaOffset == f.suggestedYChromaOffset &&
			!memcmp(&format.samplerYcbcrConversionComponents, &f.samplerYcbcrConversionComponents, sizeof(VkComponentMapping));
	}
};
std::vector<std::shared_ptr<Conversion>> formats;

// Own the reader slot until all the submissions sampling it have retired.
// An extra reference to just the allocation would allow early codec reuse.
struct Bindings;
struct Allocation
{
	std::shared_ptr<Bindings> bindings;
	std::shared_ptr<Conversion> conversion;
	VkDeviceMemory memory{};
	VkImage image{};
	VkImageView view{};
	~Allocation()
	{
		bindings.reset();
		if (view) vkDestroyImageView(device, view, nullptr);
		if (image) vkDestroyImage(device, image, nullptr);
		if (memory) vkFreeMemory(device, memory, nullptr);
	}
	bool init(const Picture& source)
	{
		VkAndroidHardwareBufferFormatPropertiesANDROID f{VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_FORMAT_PROPERTIES_ANDROID};
		VkAndroidHardwareBufferPropertiesANDROID props{VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_PROPERTIES_ANDROID};
		props.pNext = &f;
		if (vkGetAndroidHardwareBufferPropertiesANDROID(device, source->buffer, &props) != VK_SUCCESS ||
			!props.memoryTypeBits || !f.externalFormat || !(f.formatFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT))
			return false;
		// The external format supplies component mapping and chroma locations.
		// Use the same matrix and range as CPU conversion, including defaults.
		if (source->coverage)
			f.suggestedYcbcrModel = VK_SAMPLER_YCBCR_MODEL_CONVERSION_RGB_IDENTITY;
		else switch (source->color.matrix)
		{
		case AVCOL_SPC_BT470BG:
		case AVCOL_SPC_SMPTE170M:
			f.suggestedYcbcrModel = VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_601;
			break;
		case AVCOL_SPC_BT709:
			f.suggestedYcbcrModel = VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_709;
			break;
		case AVCOL_SPC_BT2020_NCL:
			f.suggestedYcbcrModel = VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_2020;
			break;
		default:
			return false;
		}
		f.suggestedYcbcrRange = source->coverage || source->color.range == AVCOL_RANGE_JPEG ?
			VK_SAMPLER_YCBCR_RANGE_ITU_FULL : VK_SAMPLER_YCBCR_RANGE_ITU_NARROW;
		for (const auto& entry : formats)
			if (entry->matches(f)) conversion = entry;
		if (!conversion)
		{
			conversion = std::make_shared<Conversion>();
			if (!conversion->create(f)) return false;
			formats.push_back(conversion);
		}

		VkExternalFormatANDROID external{VK_STRUCTURE_TYPE_EXTERNAL_FORMAT_ANDROID};
		external.externalFormat = f.externalFormat;
		VkExternalMemoryImageCreateInfo share{VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO};
		share.pNext = &external;
		share.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID;
		VkImageCreateInfo create{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
		create.pNext = &share;
		create.imageType = VK_IMAGE_TYPE_2D;
		create.extent = {source->width, source->height, 1};
		create.mipLevels = create.arrayLayers = 1;
		create.samples = VK_SAMPLE_COUNT_1_BIT;
		create.tiling = VK_IMAGE_TILING_OPTIMAL;
		create.usage = VK_IMAGE_USAGE_SAMPLED_BIT;
		if (vkCreateImage(device, &create, nullptr, &image) != VK_SUCCESS) return false;
		VkImportAndroidHardwareBufferInfoANDROID import{VK_STRUCTURE_TYPE_IMPORT_ANDROID_HARDWARE_BUFFER_INFO_ANDROID};
		import.buffer = source->buffer;
		VkMemoryDedicatedAllocateInfo dedicated{VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO};
		dedicated.pNext = &import;
		dedicated.image = image;
		VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
		alloc.pNext = &dedicated;
		alloc.allocationSize = props.allocationSize;
		alloc.memoryTypeIndex = std::countr_zero(props.memoryTypeBits);
		if (vkAllocateMemory(device, &alloc, nullptr, &memory) != VK_SUCCESS ||
			vkBindImageMemory(device, image, memory, 0) != VK_SUCCESS) return false;
		VkSamplerYcbcrConversionInfo yuv{VK_STRUCTURE_TYPE_SAMPLER_YCBCR_CONVERSION_INFO};
		yuv.conversion = conversion->yuv;
		VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
		viewInfo.pNext = &yuv;
		viewInfo.image = image;
		viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
		viewInfo.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
		return vkCreateImageView(device, &viewInfo, nullptr, &view) == VK_SUCCESS;
	}
};
struct Imported
{
	Picture source;
	std::shared_ptr<Allocation> allocation;
	std::shared_ptr<Allocation> mask;
};
using Frame = std::shared_ptr<Imported>;

// Imported VkDeviceMemory owns a reference to the AHB. Never cache
// AImage itself: only a fresh AImage authorizes sampling a new frame.
struct Cached
{
	std::weak_ptr<video::ahb::PoolState> pool;
	uint64_t epoch, id;
	video::VideoColor color;
	std::shared_ptr<Allocation> allocation;
};
constexpr size_t maxImports = 48;
std::vector<Cached> cache;

std::shared_ptr<Allocation> cachedBuffer(const Picture& frame)
{
	if (frame->hasId && frame->epoch == frame->pool->epoch.load())
	{
		for (const auto& entry : cache)
			if (entry.id == frame->id && entry.epoch == frame->epoch &&
				entry.color == frame->color && entry.pool.lock() == frame->pool)
				return entry.allocation;
	}
	return {};
}

std::shared_ptr<Allocation> importBuffer(const Picture& frame)
{
	if (auto hit = cachedBuffer(frame)) return hit;
	auto allocation = std::make_shared<Allocation>();
	if (!allocation->init(frame)) return {};
	if (frame->hasId && frame->epoch == frame->pool->epoch.load())
	{
		if (cache.size() == maxImports) cache.erase(cache.begin());
		cache.push_back({frame->pool, frame->epoch, frame->id, frame->color, allocation});
	}
	return allocation;
}
// A cache hit authorizes reuse across releases of one buffer. A staged
// allocation belongs to one particular acquired AImage, including on API
// levels without buffer IDs. A weak key never pins the reader or an image.
// All allocation references live and die on the Vulkan thread.
struct Prepared
{
	std::weak_ptr<video::ahb::Image> source;
	std::shared_ptr<Allocation> allocation;
	std::shared_ptr<Allocation> mask;
};
std::vector<Prepared> prepared;

void stage(const Picture& picture)
{
	auto allocation = importBuffer(picture);
	auto mask = picture->mask ? importBuffer(picture->mask) : nullptr;
	if (!allocation || (picture->mask && !mask))
	{
		CC_LOG_ERROR("Failed to import Android video %s", allocation ? "mask" : "color");
		picture->importFailed = true;
		return;
	}
	prepared.push_back({picture, std::move(allocation), std::move(mask)});
}

Prepared takePrepared(const Picture& picture)
{
	const auto it = std::find_if(prepared.begin(), prepared.end(), [&](const Prepared& item) {
		return item.source.lock() == picture;
	});
	if (it == prepared.end()) return {};
	auto allocation = std::move(*it);
	prepared.erase(it);
	return allocation;
}

std::unordered_map<const CCVKGPUTexture*, Frame> current;

// Keep the scene's original vertex inputs, render pass, shader, blend and
// depth state. Only the set containing the video sampler changes layout.
struct Variant
{
	ConstPtr<CCVKGPUPipelineState> original;
	std::shared_ptr<Conversion> conversion;
	std::shared_ptr<Conversion> alpha;
	uint32_t maskSlot = UINT32_MAX;
	uint32_t setIndex = 0, slot = 0;
	VkDescriptorSetLayout setLayout{};
	VkPipelineLayout layout{};
	VkPipeline pipeline{};
	~Variant()
	{
		if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
		if (layout) vkDestroyPipelineLayout(device, layout, nullptr);
		if (setLayout) vkDestroyDescriptorSetLayout(device, setLayout, nullptr);
	}
	bool init(const CCVKGPUPipelineState* pso, const Frame& frame, uint32_t index, uint32_t element)
	{
		original = pso;
		conversion = frame->allocation->conversion;
		if (frame->mask) alpha = frame->mask->conversion;
		setIndex = index;
		slot = element;
		const auto& sets = pso->gpuPipelineLayout->setLayouts;
		auto bindings = sets[index]->vkBindings;
		uint32_t position = 0;
		bool found = false;
		for (auto& binding : bindings)
		{
			if (alpha && binding.binding == 3 && binding.descriptorType == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER &&
				binding.descriptorCount == 1)
			{
				binding.pImmutableSamplers = &alpha->sampler;
				maskSlot = position;
			}
			else if (position == slot && binding.descriptorType == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER &&
				binding.descriptorCount == 1)
			{
				binding.pImmutableSamplers = &conversion->sampler;
				found = true;
			}
			position += binding.descriptorCount;
		}
		if (!found || (alpha && maskSlot == UINT32_MAX)) return false;
		VkDescriptorSetLayoutCreateInfo desc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
		desc.bindingCount = bindings.size();
		desc.pBindings = bindings.data();
		if (vkCreateDescriptorSetLayout(device, &desc, nullptr, &setLayout) != VK_SUCCESS) return false;

		std::vector<VkDescriptorSetLayout> layouts;
		for (const auto& set : sets) layouts.push_back(set->vkDescriptorSetLayout);
		layouts[index] = setLayout;
		VkPipelineLayoutCreateInfo info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
		info.setLayoutCount = layouts.size();
		info.pSetLayouts = layouts.data();
		return vkCreatePipelineLayout(device, &info, nullptr, &layout) == VK_SUCCESS &&
			createSpriteCompatiblePipeline(CCVKDevice::getInstance(), pso, layout, &pipeline) == VK_SUCCESS;
	}
};
std::vector<std::shared_ptr<Variant>> variants;

struct Draw
{
	Frame frame;
	// A read-only set may appear in several in-flight batches. Keep its
	// pool alive independently and never recycle it as a writable set.
	std::shared_ptr<const Draw> readOnly;
	std::shared_ptr<Variant> variant;
	VkDescriptorPool pool{};
	VkDescriptorSet set{};
	~Draw() { if (pool) vkDestroyDescriptorPool(device, pool, nullptr); }
	bool allocate(const CCVKGPUDescriptorSet* original)
	{
		const auto& bindings = original->gpuLayout->vkBindings;
		std::vector<VkDescriptorPoolSize> sizes;
		for (const auto& binding : bindings)
		{
			// External YCbCr samplers may consume multiple pool entries.
			sizes.push_back({binding.descriptorType, binding.descriptorCount *
				(binding.descriptorType == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ? 4u : 1u)});
		}
		VkDescriptorPoolCreateInfo desc{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
		desc.maxSets = 1;
		desc.poolSizeCount = sizes.size();
		desc.pPoolSizes = sizes.data();
		VkDescriptorPool created{};
		if (vkCreateDescriptorPool(device, &desc, nullptr, &created) != VK_SUCCESS) return false;
		pool = created;
		VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
		alloc.descriptorPool = pool;
		alloc.descriptorSetCount = 1;
		alloc.pSetLayouts = &variant->setLayout;
		VkDescriptorSet allocated{};
		if (vkAllocateDescriptorSets(device, &alloc, &allocated) != VK_SUCCESS) return false;
		set = allocated;
		return true;
	}

	bool write(const CCVKGPUDescriptorSet* original, uint32_t backBuffer)
	{
		const auto& bindings = original->gpuLayout->vkBindings;
		const auto& infos = original->instances[backBuffer].descriptorInfos;
		VkDescriptorImageInfo video{variant->conversion->sampler, frame->allocation->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
		VkDescriptorImageInfo mask{};
		if (variant->alpha)
			mask = {variant->alpha->sampler, frame->mask->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
		std::vector<VkWriteDescriptorSet> writes;
		uint32_t pos = 0;
		for (const auto& binding : bindings)
		{
			for (uint32_t j = 0; j < binding.descriptorCount; ++j, ++pos)
			{
				VkWriteDescriptorSet dst{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
				dst.dstSet = set;
				dst.dstBinding = binding.binding;
				dst.dstArrayElement = j;
				dst.descriptorType = binding.descriptorType;
				dst.descriptorCount = 1;
				if (pos == variant->slot)
					dst.pImageInfo = &video;
				else if (pos == variant->maskSlot)
					dst.pImageInfo = &mask;
				else if (binding.descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER ||
					binding.descriptorType == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC)
					dst.pBufferInfo = &infos[pos].buffer;
				else if (binding.descriptorType == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER)
					dst.pImageInfo = &infos[pos].image;
				else
					return false;
				writes.push_back(dst);
			}
		}
		vkUpdateDescriptorSets(device, writes.size(), writes.data(), 0, nullptr);
		return true;
	}
};

// One standard Sprite UBO and one external sampler. Bind the same UBO
// storage the scene updates each frame, never a snapshot of its values.
struct Bindings
{
	struct Entry
	{
		VkDescriptorBufferInfo buffer;
		std::shared_ptr<Draw> draw;
	};
	ConstPtr<CCVKGPUBufferView> view;
	std::vector<Entry> entries;

	static bool compatible(const CCVKGPUDescriptorSet& set, uint32_t slot)
	{
		const auto& bindings = set.gpuLayout->vkBindings;
		if (slot > 1 || bindings.size() != 2 || set.gpuDescriptors.size() != 2 ||
			bindings[0].descriptorCount != 1 || bindings[1].descriptorCount != 1 ||
			!set.gpuDescriptors[1 - slot].gpuBufferView)
			return false;
		const auto type = bindings[1 - slot].descriptorType;
		return type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER || type == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
	}

	std::shared_ptr<const Draw> find(const std::shared_ptr<Variant>& layout,
		const CCVKGPUDescriptorSet& original, uint32_t index) const
	{
		const auto slot = layout->slot;
		if (!compatible(original, slot) || view != original.gpuDescriptors[1 - slot].gpuBufferView)
			return {};
		const auto& info = original.instances[index].descriptorInfos[1 - slot].buffer;
		for (const auto& entry : entries)
			if (entry.draw->variant == layout && entry.buffer.buffer == info.buffer &&
				entry.buffer.offset == info.offset && entry.buffer.range == info.range)
				return entry.draw;
		return {};
	}
};

// Prepare only queued pictures of this Sprite, while descriptor allocation
// is healthy. Reuse immutable bindings when the reader returns the same AHB.
void prepareBindings(const Frame& currentFrame, const std::shared_ptr<Variant>& layout,
	const CCVKGPUDescriptorSet& original)
{
	const auto slot = layout->slot;
	if (!Bindings::compatible(original, slot)) return;
	for (auto& item : prepared)
	{
		auto source = item.source.lock();
		if (!source || source->pool != currentFrame->source->pool ||
			item.allocation->conversion != layout->conversion)
			continue;
		auto& cached = item.allocation->bindings;
		bool complete = cached != nullptr;
		if (cached)
			for (uint32_t i = 0; i < original.instances.size(); ++i)
				if (!cached->find(layout, original, i))
					complete = false;
		if (!complete)
		{
			source->bindingReady = false;
			auto bindings = std::make_shared<Bindings>();
			bindings->view = original.gpuDescriptors[1 - slot].gpuBufferView;
			for (uint32_t i = 0; i < original.instances.size(); ++i)
			{
				if (bindings->find(layout, original, i)) continue;
				auto draw = std::make_shared<Draw>();
				draw->variant = layout;
				draw->frame = std::make_shared<Imported>(Imported{source, item.allocation, {}});
				if (!draw->allocate(&original) || !draw->write(&original, i)) return;
				draw->frame.reset();
				bindings->entries.push_back({original.instances[i].descriptorInfos[1 - slot].buffer, draw});
			}
			cached = std::move(bindings);
		}
		if (!source->bindingReady) source->bindingReady = true;
	}
}

struct Batch
{
	GpuCompletion completed;
	std::vector<std::shared_ptr<Draw>> draws;
};
Batch recording;
std::vector<Batch> submittedFrames;

// Completed draws are the only safe source of spare descriptor sets.
// Hold no pictures here. Every binding is rewritten before reuse.
constexpr size_t maxSpareSets = 8;
std::vector<std::shared_ptr<Draw>> spareSets;

std::shared_ptr<Draw> takeSpare(const std::shared_ptr<Variant>& variant, size_t reserve)
{
	for (auto it = spareSets.begin(); it != spareSets.end(); ++it)
	{
		if ((*it)->variant != variant) continue;
		if (reserve)
		{
			--reserve;
			continue;
		}
		auto draw = std::move(*it);
		spareSets.erase(it);
		return draw;
	}
	return {};
}
}

void initialize(bool supported)
{
	device = CCVKDevice::getInstance()->gpuDevice()->vkDevice;
	enabled.store(supported);
}

void shutdown()
{
	enabled.store(false);
	recording = {};
	submittedFrames.clear();
	spareSets.clear();
	prepared.clear();
	current.clear();
	cache.clear();
	variants.clear();
	formats.clear();
	device = VK_NULL_HANDLE;
}

void forget(const CCVKGPUTexture* key)
{
	current.erase(key);
}

void update(const CCVKTexture* token, Picture frame)
{
	auto value = std::make_shared<Imported>();
	value->source = frame;
	// The normal cache can miss after eviction or an epoch change.
	// A staged import is valid for this exact, still-acquired image.
	auto staged = takePrepared(frame);
	value->allocation = staged.allocation ? cachedBuffer(frame) : importBuffer(frame);
	if (staged.allocation && frame->pool->draining)
		value->allocation = staged.allocation;
	if (!value->allocation)
		value->allocation = std::move(staged.allocation);
	if (frame->mask)
		value->mask = staged.mask ? std::move(staged.mask) : importBuffer(frame->mask);
	if (!value->allocation || (frame->mask && !value->mask))
	{
		frame->pool->failed = true;
		CC_LOG_ERROR("Could not import Android video image");
		return;
	}
	current[token->gpuTexture()] = std::move(value);
}

Binding bind(VkCommandBuffer cmd, const CCVKGPUPipelineState* pipeline,
	const ccstd::vector<ConstPtr<CCVKGPUDescriptorSet>>& sets,
	const ccstd::vector<VkDescriptorSet>& handles, const ccstd::vector<uint32_t>& offsets)
{
	if (current.empty() || !pipeline) return Binding::Ordinary;
	const auto count = pipeline->gpuPipelineLayout->setLayouts.size();
	for (uint32_t i = 0; i < count; ++i)
	{
		if (!sets[i]) continue;
		const auto& descriptors = sets[i]->gpuDescriptors;
		for (uint32_t j = 0; j < descriptors.size(); ++j)
		{
			const auto& view = descriptors[j].gpuTextureView;
			if (!view) continue;
			const auto it = current.find(view->gpuTexture.get());
			if (it == current.end()) continue;
			const auto& frame = it->second;
			std::shared_ptr<Variant> layout;
			for (const auto& variant : variants)
			{
				if (variant->original.get() == pipeline && variant->conversion == frame->allocation->conversion &&
					variant->alpha == (frame->mask ? frame->mask->conversion : nullptr) &&
					variant->setIndex == i && variant->slot == j)
				{
					layout = variant;
					break;
				}
			}
			if (!layout)
			{
				layout = std::make_shared<Variant>();
				if (!layout->init(pipeline, frame, i, j))
				{
					if (!frame->source->pool->failed.exchange(true))
						CC_LOG_ERROR("Could not create video Sprite pipeline");
					return Binding::Failed;
				}
				variants.push_back(layout);
			}
			const auto index = CCVKDevice::getInstance()->gpuDevice()->curBackBufferIndex;
			const auto bindDraw = [&](std::shared_ptr<Draw> draw) {
				auto bound = handles;
				bound[i] = draw->set;
				vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout->pipeline);
				vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout->layout, 0, count,
					bound.data(), offsets.size(), offsets.data());
				recording.draws.push_back(std::move(draw));
				return Binding::Video;
			};
			const auto drain = [&]() {
				const auto& cached = frame->allocation->bindings;
				auto saved = cached ? cached->find(layout, *sets[i], index) : nullptr;
				if (!saved)
				{
					if (!frame->source->pool->failed.exchange(true))
						CC_LOG_ERROR("Could not bind video Sprite descriptors");
					return Binding::Failed;
				}
				auto entry = std::make_shared<Draw>();
				entry->frame = frame;
				entry->variant = layout;
				entry->set = saved->set;
				entry->readOnly = std::move(saved);
				frame->source->pool->draining = true;
				return bindDraw(std::move(entry));
			};
			if (frame->source->pool->draining)
				return drain();
			// Leave room for delayed completion across the frame ring.
			auto draw = takeSpare(layout, 3);
			if (!draw)
			{
				draw = std::make_shared<Draw>();
				draw->variant = layout;
			}
			draw->frame = frame;
			if ((!draw->set && !draw->allocate(sets[i].get())) || !draw->write(sets[i].get(), index))
			{
				// Retry once with a completed set for this exact layout.
				// Under backpressure every spare may still be in flight.
				auto spare = takeSpare(layout, 0);
				if (!spare && draw->set)
				{
					spare = std::make_shared<Draw>();
					spare->variant = layout;
					spare->frame = frame;
					if (!spare->allocate(sets[i].get()))
						spare.reset();
				}
				else if (spare)
					spare->frame = frame;
				if (!spare || !spare->write(sets[i].get(), index))
					return drain();
				draw = std::move(spare);
			}

			prepareBindings(frame, layout, *sets[i]);
			return bindDraw(std::move(draw));
		}
	}
	return Binding::Ordinary;
}

void prepareSubmit(CCVKDevice* owner, uint32_t family)
{
	std::erase_if(submittedFrames, [](const Batch& batch) {
		if (!batch.completed->load(std::memory_order_acquire)) return false;
		for (const auto& draw : batch.draws)
		{
			if (draw->readOnly) continue;
			draw->frame.reset();
			if (spareSets.size() == maxSpareSets)
				spareSets.erase(spareSets.begin());
			spareSets.push_back(draw);
		}
		return true;
	});
	std::erase_if(prepared, [](const Prepared& item) { return item.source.expired(); });
	std::erase_if(cache, [](const Cached& entry) {
		const auto pool = entry.pool.lock();
		return !pool || entry.epoch != pool->epoch.load();
	});
	if (current.empty() && submittedFrames.empty() && recording.draws.empty())
	{
		spareSets.clear();
		variants.clear();
		if (prepared.empty()) formats.clear();
	}
	if (recording.draws.empty()) return;
	std::vector<VkImageMemoryBarrier> barriers;
	const auto acquire = [&](VkImage image) {
		if (std::any_of(barriers.begin(), barriers.end(), [&](const auto& b) { return b.image == image; }))
			return;
		VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
		b.image = image;
		b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
		b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_FOREIGN_EXT;
		b.dstQueueFamilyIndex = family;
		b.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
		b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
		barriers.push_back(b);
	};
	for (const auto& draw : recording.draws)
	{
		acquire(draw->frame->allocation->image);
		if (draw->frame->mask) acquire(draw->frame->mask->image);
	}
	// Record outside the render pass in the engine's existing early/late
	// command buffers. No new submit, queue idle or per-frame fence wait.
	owner->gpuTransportHub()->checkIn([&](const CCVKGPUCommandBuffer* cb) {
		vkCmdPipelineBarrier(cb->vkCommandBuffer, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, barriers.size(), barriers.data());
	}, false, false);
	for (auto& b : barriers)
	{
		std::swap(b.srcQueueFamilyIndex, b.dstQueueFamilyIndex);
		std::swap(b.oldLayout, b.newLayout);
		std::swap(b.srcAccessMask, b.dstAccessMask);
	}
	owner->gpuTransportHub()->checkIn([&](const CCVKGPUCommandBuffer* cb) {
		vkCmdPipelineBarrier(cb->vkCommandBuffer, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, barriers.size(), barriers.data());
	}, false, true);
}

void submitted(CCVKDevice* owner, VkResult status)
{
	if (recording.draws.empty()) return;
	if (status == VK_SUCCESS || status == VK_ERROR_DEVICE_LOST)
	{
		recording.completed = std::make_shared<std::atomic_bool>(false);
		if (status == VK_SUCCESS)
			owner->markGpuCompletion(recording.completed);
		submittedFrames.push_back(std::move(recording));
	}
	recording = {};
}
}

namespace video::ahb
{
bool available()
{
	return cc::gfx::videoSprite::enabled.load();
}

// Stage the import without replacing the current Sprite binding.
void prefetch(std::shared_ptr<Image> frame)
{
	using namespace cc;
	if (!available() || frame->importQueued) return;
	frame->importQueued = true;
	if (auto* agent = gfx::DeviceAgent::getInstance())
	{
		ENQUEUE_MESSAGE_1(agent->getMessageQueue(), PrefetchAndroidImage,
			picture, std::move(frame), {
				gfx::videoSprite::stage(picture);
			});
	}
	else
		gfx::videoSprite::stage(frame);
}

bool publish(cc::backend::TextureBackend* texture, std::shared_ptr<Image> frame)
{
	using namespace cc;
	if (!available() || !texture || !frame || frame->pool->failed) return false;
	auto* sprite = static_cast<backend::Texture2DGFX*>(texture);
	auto* key = sprite->prepareVideoBinding();
	if (!key) return false;
	auto* token = static_cast<const gfx::CCVKTexture*>(key->getRaw());
	if (auto* agent = gfx::DeviceAgent::getInstance())
	{
		ENQUEUE_MESSAGE_2(agent->getMessageQueue(), AndroidVideoImage,
			target, token, picture, std::move(frame), {
				gfx::videoSprite::update(target, std::move(picture));
			});
	}
	else
		gfx::videoSprite::update(token, std::move(frame));
	return true;
}
}
