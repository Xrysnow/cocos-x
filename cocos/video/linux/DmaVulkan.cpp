#include "DmaVulkan.h"
#if CC_VIDEO_DMABUF
#include "DmaFrame.h"
#include "video/VideoCommon.h"
#include "video/ffmpeg/Vp9Alpha.h"
#include "gfx-vulkan/VKDevice.h"
#include "gfx-vulkan/VKTexture.h"
#include "gfx-agent/DeviceAgent.h"
#include "base/threading/MessageQueue.h"
#include "renderer/backend/gfx/TextureGFX.h"
#include <algorithm>
#include <fcntl.h>
#include <mutex>
#include <unistd.h>
#include <unordered_map>
#include <vector>
extern "C"
{
#include <libavutil/hwcontext.h>
#include <libavutil/hwcontext_drm.h>
}

namespace video::native
{
	using namespace cc;

	namespace
	{
		constexpr auto dmaBuf = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
		std::mutex registry;
		VkPhysicalDevice adapter{};
		VkDevice active{};

		bool supported(VkFormat format, uint64_t modifier, uint32_t width, uint32_t height)
		{
			VkDrmFormatModifierPropertiesListEXT list{VK_STRUCTURE_TYPE_DRM_FORMAT_MODIFIER_PROPERTIES_LIST_EXT};
			VkFormatProperties2 properties{VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2};
			properties.pNext = &list;
			vkGetPhysicalDeviceFormatProperties2(adapter, format, &properties);
			std::vector<VkDrmFormatModifierPropertiesEXT> modifiers(list.drmFormatModifierCount);
			list.pDrmFormatModifierProperties = modifiers.data();
			vkGetPhysicalDeviceFormatProperties2(adapter, format, &properties);
			if (std::none_of(modifiers.begin(), modifiers.end(), [modifier](const auto& m) {
				return m.drmFormatModifier == modifier && m.drmFormatModifierPlaneCount == 1 &&
					(m.drmFormatModifierTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT);
			})) return false;

			VkPhysicalDeviceExternalImageFormatInfo external{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO};
			external.handleType = dmaBuf;
			VkPhysicalDeviceImageDrmFormatModifierInfoEXT drm{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_DRM_FORMAT_MODIFIER_INFO_EXT};
			drm.pNext = &external;
			drm.drmFormatModifier = modifier;
			drm.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			VkPhysicalDeviceImageFormatInfo2 info{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2};
			info.pNext = &drm;
			info.format = format;
			info.type = VK_IMAGE_TYPE_2D;
			info.tiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT;
			info.usage = VK_IMAGE_USAGE_SAMPLED_BIT;
			VkExternalImageFormatProperties imported{VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES};
			VkImageFormatProperties2 result{VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2};
			result.pNext = &imported;
			if (vkGetPhysicalDeviceImageFormatProperties2(adapter, &info, &result) != VK_SUCCESS) return false;
			const auto flags = imported.externalMemoryProperties.externalMemoryFeatures;
			const auto limit = result.imageFormatProperties.maxExtent;
			return (flags & VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT) &&
				!(flags & VK_EXTERNAL_MEMORY_FEATURE_DEDICATED_ONLY_BIT) && width <= limit.width && height <= limit.height;
		}
	}

	struct Surface
	{
		struct Plane
		{
			VkDeviceMemory memory{};
			VkImage image{};
			VkImageView view{};

			bool create(VkFormat format, uint32_t width, uint32_t height, const AVDRMObjectDescriptor& object,
				const AVDRMPlaneDescriptor& plane)
			{
				if (object.fd < 0 || !object.size || plane.pitch <= 0 || plane.offset < 0 ||
					!supported(format, object.format_modifier, width, height))
					return false;
				VkMemoryFdPropertiesKHR props{VK_STRUCTURE_TYPE_MEMORY_FD_PROPERTIES_KHR};
				if (vkGetMemoryFdPropertiesKHR(active, dmaBuf, object.fd, &props) != VK_SUCCESS) return false;

				// VA exports separate layers, often sharing a single tiled object.
				// Bind at that layer's byte offset. Never infer UV from visible height.
				VkSubresourceLayout layout{};
				layout.rowPitch = plane.pitch;
				VkImageDrmFormatModifierExplicitCreateInfoEXT drm{VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_EXPLICIT_CREATE_INFO_EXT};
				drm.drmFormatModifier = object.format_modifier;
				drm.drmFormatModifierPlaneCount = 1;
				drm.pPlaneLayouts = &layout;
				VkExternalMemoryImageCreateInfo external{VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO};
				external.pNext = &drm;
				external.handleTypes = dmaBuf;
				VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
				info.pNext = &external;
				info.imageType = VK_IMAGE_TYPE_2D;
				info.format = format;
				info.extent = {width, height, 1};
				info.mipLevels = info.arrayLayers = 1;
				info.samples = VK_SAMPLE_COUNT_1_BIT;
				info.tiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT;
				info.usage = VK_IMAGE_USAGE_SAMPLED_BIT;
				if (vkCreateImage(active, &info, nullptr, &image) != VK_SUCCESS) return false;

				VkMemoryRequirements req{};
				vkGetImageMemoryRequirements(active, image, &req);
				const auto bits = req.memoryTypeBits & props.memoryTypeBits;
				const VkDeviceSize offset = plane.offset;
				if (!bits || offset % req.alignment || offset > object.size || req.size > object.size - offset) return false;
				VkImportMemoryFdInfoKHR fd{VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR};
				fd.handleType = dmaBuf;
				fd.fd = fcntl(object.fd, F_DUPFD_CLOEXEC, 0);
				if (fd.fd < 0) return false;
				VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
				alloc.pNext = &fd;
				alloc.allocationSize = object.size;
				while (!(bits & (1u << alloc.memoryTypeIndex))) ++alloc.memoryTypeIndex;
				if (vkAllocateMemory(active, &alloc, nullptr, &memory) != VK_SUCCESS)
				{
					close(fd.fd); // Vulkan takes ownership only on success.
					return false;
				}
				if (vkBindImageMemory(active, image, memory, offset) != VK_SUCCESS) return false;

				VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
				v.image = image;
				v.viewType = VK_IMAGE_VIEW_TYPE_2D;
				v.format = format;
				v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
				return vkCreateImageView(active, &v, nullptr, &view) == VK_SUCCESS;
			}
		};

		Plane planes[3]; // Y, UV and the optional VP9 mask's Y
		VkDevice device = active;

		void release()
		{
			for (auto& p : planes)
			{
				if (p.view) vkDestroyImageView(device, p.view, nullptr);
				if (p.image) vkDestroyImage(device, p.image, nullptr);
				if (p.memory) vkFreeMemory(device, p.memory, nullptr);
				p = {};
			}
		}
		~Surface() { release(); }
	};

	namespace
	{
		// Worker-created objects can still be queued when the device shuts down.
		std::vector<std::shared_ptr<Surface>> surfaces;
		struct Binding
		{
			std::shared_ptr<Image> source;
			VkImage image;
		};
		std::unordered_map<gfx::CCVKGPUTexture*, Binding> bindings;
		void retire()
		{
			std::erase_if(surfaces, [](const auto& item) { return item.use_count() == 1; });
		}
	}

	void initialize(VkPhysicalDevice physical, VkDevice device)
	{
		std::lock_guard lock(registry);
		adapter = physical;
		active = device;
	}

	void shutdown()
	{
		std::lock_guard lock(registry);
		active = {};
		adapter = {};
		bindings.clear();
		for (auto& surface : surfaces) surface->release();
		surfaces.clear();
	}

	bool canShare(const AVCodecContext& codec)
	{
		const auto* hw = codec.hw_device_ctx ?
			reinterpret_cast<AVHWDeviceContext*>(codec.hw_device_ctx->data) : nullptr;
		std::lock_guard lock(registry);
		return active && hw && hw->type == AV_HWDEVICE_TYPE_VAAPI;
	}

	// A direct DRM mapping synchronizes the VA surface without mapping its
	// pixels to the CPU. Retain both mappings until the last draw retires.
	static const AVDRMFrameDescriptor* exportFrame(const AVCodecContext& codec, const AVFrame& frame,
		bool tenBit, std::shared_ptr<AVFrame>& mapping)
	{
		if (frame.format != AV_PIX_FMT_VAAPI || !frame.hw_frames_ctx || !codec.hw_device_ctx ||
			frame.width <= 0 || frame.height <= 0 || (frame.flags & AV_FRAME_FLAG_CORRUPT) ||
			frame.decode_error_flags || frame.crop_top || frame.crop_left || frame.crop_bottom || frame.crop_right)
			return {};
		const auto* pool = reinterpret_cast<const AVHWFramesContext*>(frame.hw_frames_ctx->data);
		if (!pool || !pool->device_ref || pool->device_ref->data != codec.hw_device_ctx->data ||
			pool->format != frame.format || pool->sw_format != (tenBit ? AV_PIX_FMT_P010LE : AV_PIX_FMT_NV12))
			return {};
		mapping.reset(av_frame_alloc(), [](AVFrame* p) { av_frame_free(&p); });
		auto* mapped = mapping.get();
		if (!mapped) return {};
		mapped->format = AV_PIX_FMT_DRM_PRIME;
		if (av_hwframe_map(mapped, &frame, AV_HWFRAME_MAP_READ | AV_HWFRAME_MAP_DIRECT) < 0 ||
			mapped->format != AV_PIX_FMT_DRM_PRIME || !mapped->data[0]) return {};
		const auto& desc = *reinterpret_cast<const AVDRMFrameDescriptor*>(mapped->data[0]);
		if (desc.nb_layers != 2 || desc.nb_objects < 1 || desc.nb_objects > AV_DRM_MAX_PLANES ||
			desc.layers[0].format != (tenBit ? MKTAG('R','1','6',' ') : MKTAG('R','8',' ',' ')) ||
			desc.layers[1].format != (tenBit ? MKTAG('G','R','3','2') : MKTAG('G','R','8','8')))
			return {};
		return &desc;
	}

	std::shared_ptr<Image> importFrame(const AVCodecContext& codec, const AVFrame& frame,
		const AVCodecParameters& stream)
	{
		const auto color = VideoColor::fromStream(stream).resolve(frame);
		if (color.matrix != AVCOL_SPC_BT709 && color.matrix != AVCOL_SPC_BT470BG &&
			color.matrix != AVCOL_SPC_SMPTE170M) return {};
		const auto* pool = frame.hw_frames_ctx ?
			reinterpret_cast<const AVHWFramesContext*>(frame.hw_frames_ctx->data) : nullptr;
		if (!pool) return {};
		auto picture = std::make_shared<Image>();
		picture->color = color;
		picture->tenBit = pool->sw_format == AV_PIX_FMT_P010LE;
		const auto* main = exportFrame(codec, frame, picture->tenBit, picture->mapping);
		if (!main) return {};
		const AVDRMFrameDescriptor* alpha = nullptr;
		if (const auto* mask = ffmpeg::Vp9Alpha::mask(frame))
		{
			if (mask->width != frame.width || mask->height != frame.height) return {};
			alpha = exportFrame(codec, *mask, false, picture->alphaMapping);
			if (!alpha) return {}; // retry the complete picture through readback
		}

		std::lock_guard lock(registry);
		if (!active) return {};
		retire();
		auto surface = std::make_shared<Surface>();
		for (int i = 0; i < (alpha ? 3 : 2); ++i)
		{
			const auto& desc = i == 2 ? *alpha : *main;
			const int chroma = i == 1;
			const bool wide = i != 2 && picture->tenBit;
			const auto& layer = desc.layers[chroma];
			const auto& plane = layer.planes[0];
			if (layer.nb_planes != 1 || plane.object_index < 0 || plane.object_index >= desc.nb_objects)
				return {};
			const auto format = chroma ? (wide ? VK_FORMAT_R16G16_UNORM : VK_FORMAT_R8G8_UNORM)
				: (wide ? VK_FORMAT_R16_UNORM : VK_FORMAT_R8_UNORM);
			const uint32_t width = (static_cast<uint32_t>(frame.width) + chroma) >> chroma;
			const uint32_t height = (static_cast<uint32_t>(frame.height) + chroma) >> chroma;
			if (plane.pitch < static_cast<ptrdiff_t>(width) * (1 + chroma) * (wide ? 2 : 1) ||
				!surface->planes[i].create(format, width, height, desc.objects[plane.object_index], plane))
				return {};
		}
		picture->surface = surfaces.emplace_back(std::move(surface));
		return picture;
	}

	void forget(gfx::CCVKGPUTexture* texture)
	{
		auto it = bindings.find(texture);
		if (it == bindings.end()) return;
		// Retain the AVFrame until the last descriptor using it has retired.
		gfx::CCVKDevice::getInstance()->gpuRecycleBin()->retain(std::move(it->second.source));
		bindings.erase(it);
	}

	static void render(gfx::CCVKTexture* y, gfx::CCVKTexture* uv, gfx::CCVKTexture* alpha,
		const std::shared_ptr<Image>& image)
	{
		auto& surface = *image->surface;
		if (!surface.planes[0].view || !surface.planes[1].view || (alpha && !surface.planes[2].view)) return;
		gfx::CCVKTexture* targets[] = {y, uv, alpha};
		for (int i = 0; i < (alpha ? 3 : 2); ++i)
		{
			auto& p = surface.planes[i];
			auto* target = targets[i];
			target->adoptVideoImage(p.image, p.view);
			p.view = {}; // the view now belongs to the GFX recycler
			bindings.emplace(target->gpuTexture(), Binding{image, p.image});
		}
	}

	bool publish(backend::TextureBackend* y, backend::TextureBackend* uv,
		const std::shared_ptr<Image>& picture, backend::TextureBackend* alpha)
	{
		if (!y || !uv || !picture || !picture->surface || bool(picture->alphaMapping) != bool(alpha)) return false;
		const auto token = [](backend::TextureBackend* texture) -> gfx::CCVKTexture* {
			const auto* key = static_cast<backend::Texture2DGFX*>(texture)->prepareForUpload();
			return key ? static_cast<gfx::CCVKTexture*>(const_cast<gfx::Texture*>(key->getRaw())) : nullptr;
		};
		auto* luma = token(y);
		auto* chroma = token(uv);
		auto* mask = alpha ? token(alpha) : nullptr;
		if (!luma || !chroma || (alpha && !mask)) return false;
		if (auto* agent = gfx::DeviceAgent::getInstance())
		{
			ENQUEUE_MESSAGE_4(agent->getMessageQueue(), PublishDmaFrame,
				first, luma, second, chroma, third, mask, source, picture, {
					render(first, second, third, source);
				});
		}
		else
			render(luma, chroma, mask, picture);
		return true;
	}

	void prepareSubmit(gfx::CCVKDevice* device, uint32_t family)
	{
		{
			std::unique_lock lock(registry, std::try_to_lock);
			if (lock) retire();
		}
		if (bindings.empty()) return;
		// A paused Sprite can be drawn multiple times without another publish.
		for (bool late : {false, true})
		{
			device->gpuTransportHub()->checkIn([&](const gfx::CCVKGPUCommandBuffer* cmd) {
				for (const auto& [key, binding] : bindings)
				{
					VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
					b.srcAccessMask = late ? VK_ACCESS_SHADER_READ_BIT : 0;
					b.dstAccessMask = late ? 0 : VK_ACCESS_SHADER_READ_BIT;
					b.oldLayout = late ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_GENERAL;
					b.newLayout = late ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
					b.srcQueueFamilyIndex = late ? family : VK_QUEUE_FAMILY_FOREIGN_EXT;
					b.dstQueueFamilyIndex = late ? VK_QUEUE_FAMILY_FOREIGN_EXT : family;
					b.image = binding.image;
					b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
					vkCmdPipelineBarrier(cmd->vkCommandBuffer,
						late ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
						late ? VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT : VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
						0, 0, nullptr, 0, nullptr, 1, &b);
				}
			}, false, late);
		}
	}
}
#endif
