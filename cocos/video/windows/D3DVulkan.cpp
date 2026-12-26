#include "D3DFrame.h"
#include "D3DVulkan.h"

#if defined(CC_USE_VULKAN)
#include "D3DAlpha.h"
#include "video/ffmpeg/Vp9Alpha.h"
#include "gfx-vulkan/VKDevice.h"
#include "gfx-vulkan/VKTexture.h"
#include "gfx-agent/DeviceAgent.h"
#include "base/threading/MessageQueue.h"
#include "renderer/backend/gfx/TextureGFX.h"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <mutex>
#include <unordered_map>
#include <cstring>
extern "C"
{
#include <libavutil/frame.h>
#include <libavutil/hwcontext.h>
#include <libavutil/hwcontext_d3d11va.h>
}

namespace video::d3d
{
	using namespace cc;
	using Microsoft::WRL::ComPtr;

	// One output per player. The processor reads the actual decoder array
	// slice and writes directly to the image sampled by the Sprite.
	struct Surface
	{
		ComPtr<ID3D11VideoProcessorEnumerator> formats;
		ComPtr<ID3D11VideoProcessor> processor;
		ComPtr<ID3D11Texture2D> output;
		ComPtr<ID3D11VideoProcessorOutputView> target;
		std::unique_ptr<AlphaPass> alpha;
		ComPtr<IDXGIKeyedMutex> mutex;
		uint64_t key = 0;
		VkDevice device{};
		VkImage image{};
		VkImageView view{};
		VkDeviceMemory memory{};

		void release()
		{
			if (view) vkDestroyImageView(device, view, nullptr);
			if (image) vkDestroyImage(device, image, nullptr);
			if (memory) vkFreeMemory(device, memory, nullptr);
			view = {};
			image = {};
			memory = {};
		}

		~Surface() { release(); }

		bool create(const AVD3D11VADeviceContext& ctx, UINT w, UINT h, DXGI_FORMAT source, bool hasAlpha)
		{
			D3D11_VIDEO_PROCESSOR_CONTENT_DESC content{};
			content.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
			content.InputWidth = content.OutputWidth = w;
			content.InputHeight = content.OutputHeight = h;
			content.InputFrameRate = content.OutputFrameRate = {60, 1};
			content.Usage = D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;
			auto* video = ctx.video_device;
			const auto rgba = DXGI_FORMAT_R8G8B8A8_UNORM;
			UINT inputFlags{}, outputFlags{};
			if (!video || !ctx.video_context ||
				FAILED(video->CreateVideoProcessorEnumerator(&content, &formats)) ||
				FAILED(formats->CheckVideoProcessorFormat(source, &inputFlags)) ||
				!(inputFlags & D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_INPUT) ||
				FAILED(formats->CheckVideoProcessorFormat(rgba, &outputFlags)) ||
				!(outputFlags & D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_OUTPUT) ||
				FAILED(video->CreateVideoProcessor(formats.Get(), 0, &processor))) return false;

			D3D11_TEXTURE2D_DESC desc{};
			desc.Width = w;
			desc.Height = h;
			desc.Format = rgba;
			desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
			desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
			desc.MiscFlags = D3D11_RESOURCE_MISC_SHARED_NTHANDLE | D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX;
			D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC out{};
			out.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
			ComPtr<IDXGIResource1> resource;
			HANDLE handle{};
			if (FAILED(ctx.device->CreateTexture2D(&desc, nullptr, &output)) ||
				FAILED(video->CreateVideoProcessorOutputView(output.Get(), formats.Get(), &out, &target))) return false;
			if (hasAlpha)
			{
				alpha = std::make_unique<AlphaPass>();
				if (!alpha->create(ctx.device, output.Get(), w, h)) return false;
			}
			if (FAILED(output.As(&mutex)) || FAILED(output.As(&resource)) ||
				FAILED(resource->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE,
					nullptr, &handle))) return false;
			const bool result = importTexture(handle, w, h);
			CloseHandle(handle);
			return result;
		}

		bool importTexture(HANDLE handle, UINT w, UINT h)
		{
			constexpr auto type = VK_EXTERNAL_MEMORY_HANDLE_TYPE_D3D11_TEXTURE_BIT;
			VkMemoryWin32HandlePropertiesKHR props{VK_STRUCTURE_TYPE_MEMORY_WIN32_HANDLE_PROPERTIES_KHR};
			if (vkGetMemoryWin32HandlePropertiesKHR(device, type, handle, &props) != VK_SUCCESS) return false;
			VkExternalMemoryImageCreateInfo external{VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO};
			external.handleTypes = type;
			VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
			info.pNext = &external;
			info.imageType = VK_IMAGE_TYPE_2D;
			info.format = VK_FORMAT_R8G8B8A8_UNORM;
			info.extent = {w, h, 1};
			info.mipLevels = info.arrayLayers = 1;
			info.samples = VK_SAMPLE_COUNT_1_BIT;
			info.tiling = VK_IMAGE_TILING_OPTIMAL;
			info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
			if (vkCreateImage(device, &info, nullptr, &image) != VK_SUCCESS) return false;
			VkMemoryRequirements req;
			vkGetImageMemoryRequirements(device, image, &req);
			const auto bits = req.memoryTypeBits & props.memoryTypeBits;
			if (!bits) return false;
			VkMemoryDedicatedAllocateInfo dedicated{VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO};
			dedicated.image = image;
			VkImportMemoryWin32HandleInfoKHR win{VK_STRUCTURE_TYPE_IMPORT_MEMORY_WIN32_HANDLE_INFO_KHR};
			win.pNext = &dedicated;
			win.handleType = type;
			win.handle = handle;
			VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
			alloc.pNext = &win;
			alloc.allocationSize = req.size;
			while (!(bits & (1u << alloc.memoryTypeIndex))) ++alloc.memoryTypeIndex;
			if (vkAllocateMemory(device, &alloc, nullptr, &memory) != VK_SUCCESS ||
				vkBindImageMemory(device, image, memory, 0) != VK_SUCCESS) return false;
			VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
			v.image = image;
			v.viewType = VK_IMAGE_VIEW_TYPE_2D;
			v.format = info.format;
			v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
			return vkCreateImageView(device, &v, nullptr, &view) == VK_SUCCESS;
		}

		bool blit(const Image& picture)
		{
			auto* hw = reinterpret_cast<AVHWDeviceContext*>(picture.pool->device->data);
			auto& ctx = *static_cast<AVD3D11VADeviceContext*>(hw->hwctx);
			const auto& frame = *picture.frame;
			auto* texture = reinterpret_cast<ID3D11Texture2D*>(frame.data[0]);
			D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC desc{};
			desc.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
			desc.Texture2D.ArraySlice = static_cast<UINT>(reinterpret_cast<uintptr_t>(frame.data[1]));
			ComPtr<ID3D11VideoProcessorInputView> input;
			if (FAILED(ctx.video_device->CreateVideoProcessorInputView(texture, formats.Get(), &desc, &input)) ||
				mutex->AcquireSync(key, 1000) != S_OK) return false;

			ctx.lock(ctx.lock_ctx);
			auto* video = ctx.video_context;
			auto* vp = processor.Get();
			const RECT rect{0, 0, frame.width, frame.height};
			video->VideoProcessorSetStreamFrameFormat(vp, 0, D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE);
			video->VideoProcessorSetStreamAutoProcessingMode(vp, 0, FALSE);
			video->VideoProcessorSetStreamSourceRect(vp, 0, TRUE, &rect);
			video->VideoProcessorSetStreamDestRect(vp, 0, TRUE, &rect);
			video->VideoProcessorSetOutputTargetRect(vp, TRUE, &rect);
			video->VideoProcessorSetOutputAlphaFillMode(vp, D3D11_VIDEO_PROCESSOR_ALPHA_FILL_MODE_OPAQUE, 0);
			D3D11_VIDEO_PROCESSOR_COLOR_SPACE source{}, destination{};
			source.YCbCr_Matrix = picture.color.matrix == AVCOL_SPC_BT709;
			source.Nominal_Range = picture.color.range == AVCOL_RANGE_JPEG ?
				D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_0_255 : D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_16_235;
			destination.Nominal_Range = D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_0_255;
			video->VideoProcessorSetStreamColorSpace(vp, 0, &source);
			video->VideoProcessorSetOutputColorSpace(vp, &destination);
			D3D11_VIDEO_PROCESSOR_STREAM stream{};
			stream.Enable = TRUE;
			stream.pInputSurface = input.Get();
			bool ok = SUCCEEDED(video->VideoProcessorBlt(vp, target.Get(), 0, 1, &stream));
			// Missing WebM masks keep the opaque fill from this frame's blit.
			if (const auto* mask = ffmpeg::Vp9Alpha::mask(frame); ok && mask)
				ok = alpha && alpha->draw(ctx.device_context, *mask);
			ctx.device_context->Flush();
			ctx.unlock(ctx.lock_ctx);
			if (mutex->ReleaseSync(key + 1) != S_OK) return false;
			++key;
			return ok;
		}
	};

	namespace
	{
		// Opening and closing a worker can overlap renderer teardown. Keep a
		// reference to every imported allocation until its last use retires.
		std::mutex registry;
		VkDevice active{};
		LUID adapterId{};
		VkExtent3D maximum{};
		std::vector<std::shared_ptr<Surface>> surfaces;
		// Only the renderer touches bindings and advances mutex keys.
		std::unordered_map<gfx::CCVKGPUTexture*, std::shared_ptr<Surface>> bindings;

		void retire()
		{
			std::erase_if(surfaces, [](const auto& surface) { return surface.use_count() == 1; });
		}
	}

	void initialize(VkPhysicalDevice physical, VkDevice device)
	{
		VkPhysicalDeviceIDProperties id{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES};
		VkPhysicalDeviceProperties2 props{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
		props.pNext = &id;
		vkGetPhysicalDeviceProperties2(physical, &props);
		VkPhysicalDeviceExternalImageFormatInfo external{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO};
		external.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_D3D11_TEXTURE_BIT;
		VkPhysicalDeviceImageFormatInfo2 info{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2};
		info.pNext = &external;
		info.format = VK_FORMAT_R8G8B8A8_UNORM;
		info.type = VK_IMAGE_TYPE_2D;
		info.tiling = VK_IMAGE_TILING_OPTIMAL;
		info.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
		VkExternalImageFormatProperties imported{VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES};
		VkImageFormatProperties2 result{VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2};
		result.pNext = &imported;
		if (!id.deviceLUIDValid || vkGetPhysicalDeviceImageFormatProperties2(physical, &info, &result) != VK_SUCCESS ||
			!(imported.externalMemoryProperties.externalMemoryFeatures & VK_EXTERNAL_MEMORY_FEATURE_IMPORTABLE_BIT))
			return;
		std::lock_guard lock(registry);
		std::memcpy(&adapterId, id.deviceLUID, sizeof(adapterId));
		maximum = result.imageFormatProperties.maxExtent;
		active = device;
	}

	void shutdown()
	{
		std::lock_guard lock(registry);
		active = {};
		bindings.clear();
		for (const auto& surface : surfaces) surface->release();
		surfaces.clear();
	}

	std::shared_ptr<Surface> createSurface(const AVBufferRef* device, int width, int height, bool tenBit, bool alpha)
	{
		const auto* hw = reinterpret_cast<const AVHWDeviceContext*>(device->data);
		const auto& ctx = *static_cast<AVD3D11VADeviceContext*>(hw->hwctx);
		ComPtr<IDXGIDevice> dxgi;
		ComPtr<IDXGIAdapter> adapter;
		DXGI_ADAPTER_DESC desc{};
		std::lock_guard lock(registry);
		if (!active || static_cast<UINT>(width) > maximum.width || static_cast<UINT>(height) > maximum.height ||
			FAILED(ctx.device->QueryInterface(IID_PPV_ARGS(&dxgi))) || FAILED(dxgi->GetAdapter(&adapter)) ||
			FAILED(adapter->GetDesc(&desc)) || std::memcmp(&desc.AdapterLuid, &adapterId, sizeof(adapterId))) return {};
		retire();
		auto surface = std::make_shared<Surface>();
		surface->device = active;
		if (!surface->create(ctx, width, height, tenBit ? DXGI_FORMAT_P010 : DXGI_FORMAT_NV12, alpha)) return {};
		return surfaces.emplace_back(std::move(surface));
	}

	void forget(gfx::CCVKGPUTexture* texture)
	{
		auto it = bindings.find(texture);
		if (it == bindings.end()) return;
		gfx::CCVKDevice::getInstance()->gpuRecycleBin()->retain(it->second);
		bindings.erase(it);
	}

	static void render(gfx::CCVKTexture* target, const std::shared_ptr<Image>& picture)
	{
		auto& reader = *picture->pool;
		auto& surface = *reader.surface;
		if (reader.failed || !surface.image || !surface.blit(*picture))
		{
			reader.failed = true;
			return;
		}
		if (surface.view)
		{
			target->adoptVideoImage(surface.image, surface.view);
			surface.view = {}; // the ordinary GFX view recycler now owns it
			bindings.emplace(target->gpuTexture(), reader.surface);
		}
	}

	bool publish(backend::TextureBackend* texture, const std::shared_ptr<Image>& image)
	{
		if (!texture || !image || !image->pool->surface || !image->frame) return false;
		auto* key = static_cast<backend::Texture2DGFX*>(texture)->prepareForUpload();
		if (!key || key->getWidth() != static_cast<uint32_t>(image->frame->width) ||
			key->getHeight() != static_cast<uint32_t>(image->frame->height) ||
			key->getFormat() != gfx::Format::RGBA8) return false;
		auto* token = static_cast<gfx::CCVKTexture*>(const_cast<gfx::Texture*>(key->getRaw()));
		if (auto* agent = gfx::DeviceAgent::getInstance())
		{
			ENQUEUE_MESSAGE_2(agent->getMessageQueue(), PublishD3DFrame,
				target, token, source, image, {
					render(target, source);
				});
		}
		else
			render(token, image);
		return !image->pool->failed;
	}

	void Submission::prepare(gfx::CCVKDevice* device, uint32_t family)
	{
		{
			std::unique_lock lock(registry, std::try_to_lock);
			if (lock) retire();
		}
		if (bindings.empty()) return;
		// A paused Sprite can be drawn again without another publish. Bracket
		// every graphics submission that may sample an imported texture.
		for (const auto& [texture, surface] : bindings)
		{
			memory.push_back(surface->memory);
			acquire.push_back(surface->key);
			release.push_back(surface->key + 1);
			timeouts.push_back(1000);
		}
		for (bool late : {false, true})
		{
			device->gpuTransportHub()->checkIn([&](const gfx::CCVKGPUCommandBuffer* cmd) {
				for (const auto& [texture, surface] : bindings)
				{
					VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
					barrier.srcAccessMask = late ? VK_ACCESS_SHADER_READ_BIT : 0;
					barrier.dstAccessMask = late ? 0 : VK_ACCESS_SHADER_READ_BIT;
					barrier.oldLayout = late ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_GENERAL;
					barrier.newLayout = late ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
					barrier.srcQueueFamilyIndex = late ? family : VK_QUEUE_FAMILY_EXTERNAL;
					barrier.dstQueueFamilyIndex = late ? VK_QUEUE_FAMILY_EXTERNAL : family;
					barrier.image = surface->image;
					barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
					vkCmdPipelineBarrier(cmd->vkCommandBuffer,
						late ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
						late ? VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT : VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
						0, 0, nullptr, 0, nullptr, 1, &barrier);
				}
			}, false, late);
		}
	}

	void Submission::submitted(VkResult result)
	{
		if (result == VK_SUCCESS)
			for (const auto& [texture, surface] : bindings) ++surface->key;
	}

	void Submission::attach(VkSubmitInfo& info)
	{
		if (memory.empty()) return;
		sync.acquireCount = sync.releaseCount = static_cast<uint32_t>(memory.size());
		sync.pAcquireSyncs = sync.pReleaseSyncs = memory.data();
		sync.pAcquireKeys = acquire.data();
		sync.pReleaseKeys = release.data();
		sync.pAcquireTimeouts = timeouts.data();
		sync.pNext = info.pNext;
		info.pNext = &sync;
	}
}
#else
namespace video::d3d
{
	std::shared_ptr<Surface> createSurface(const AVBufferRef*, int, int, bool, bool) { return {}; }
	bool publish(cc::backend::TextureBackend*, const std::shared_ptr<Image>&) { return false; }
}
#endif
