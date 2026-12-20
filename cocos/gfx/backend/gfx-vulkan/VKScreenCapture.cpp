#include "VKScreenCapture.h"

#include <climits>
#include <utility>

namespace cc::gfx {

CCVKScreenCapture::Copy::~Copy() {
    if (buffer) vmaDestroyBuffer(allocator, buffer, allocation);
}

CCVKScreenCapture::~CCVKScreenCapture() {
    drain();
}

void CCVKScreenCapture::record(CCVKGPUTransportHub *hub, const CCVKGPUSwapchain &chain,
                               const Viewport &area, CCVKDevice::ScreenCapture consume) {
    const auto &info = chain.createInfo;
    const bool bgra = info.imageFormat == VK_FORMAT_B8G8R8A8_UNORM || info.imageFormat == VK_FORMAT_B8G8R8A8_SRGB;
    const bool rgba = info.imageFormat == VK_FORMAT_R8G8B8A8_UNORM || info.imageFormat == VK_FORMAT_R8G8B8A8_SRGB;
    if (_device->deviceLost || chain.curImageIndex >= chain.swapchainImages.size() ||
        (!bgra && !rgba) || !(info.imageUsage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT)) {
        CC_LOG_ERROR("Vulkan screen capture unavailable for this drawable");
        return;
    }
    const auto w = area.width;
    const auto h = area.height;
    if (!w || !h || area.left < 0 || area.top < 0 ||
        uint64_t(area.left) + w > info.imageExtent.width || uint64_t(area.top) + h > info.imageExtent.height ||
        w > INT_MAX || h > INT_MAX || w > SIZE_MAX / 4 / h || w > PTRDIFF_MAX / 3 / h) {
        CC_LOG_ERROR("Invalid Vulkan screen capture rectangle");
        return;
    }

    auto *copy = prepare(w, h, bgra, std::move(consume));
    if (!copy) return;
    auto buffer = copy->buffer;
    try {
        // Append after the normal transition to PRESENT. The frame's render-finished
        // semaphore also covers the copy and the return to PRESENT.
        hub->checkIn([&](const CCVKGPUCommandBuffer *cmd) {
            const auto cb = cmd->vkCommandBuffer;
            VkImageMemoryBarrier swap{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            swap.srcQueueFamilyIndex = swap.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            swap.image = chain.swapchainImages[chain.curImageIndex];
            swap.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            swap.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            swap.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
            swap.oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
            swap.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
            vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 0, 0, nullptr, 0, nullptr, 1, &swap);
            VkBufferImageCopy region{};
            region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            region.imageOffset = {area.left, area.top, 0};
            region.imageExtent = {w, h, 1};
            vkCmdCopyImageToBuffer(cb, swap.image, swap.newLayout, buffer, 1, &region);

            std::swap(swap.oldLayout, swap.newLayout);
            swap.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
            swap.dstAccessMask = 0;
            VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
            host.srcQueueFamilyIndex = host.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            host.buffer = buffer;
            host.size = VkDeviceSize(w) * h * 4;
            host.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
            vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_PIPELINE_STAGE_HOST_BIT | VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                                 0, 0, nullptr, 1, &host, 1, &swap);
        }, false, true);
    } catch (...) {
        // Keep any earlier offscreen copies recorded into this same frame.
        _recording.pop_back();
        throw;
    }
}

CCVKScreenCapture::Copy *CCVKScreenCapture::prepare(uint32_t w, uint32_t h, bool bgra,
                                                    CCVKDevice::ScreenCapture consume) {
    // Reserve both the storage and the list node before recording. Later
    // transfers between queues must not allocate after the GPU accepts work.
    if (!_worker.joinable()) {
        _stopping = false;
        _worker = std::thread([this] { run(); });
    }
    auto &copy = _recording.emplace_back();
    copy.allocator = _device->memoryAllocator;
    copy.width = w;
    copy.height = h;
    copy.slot = _device->curBackBufferIndex;
    copy.bgra = bgra;
    copy.consume = std::move(consume);

    VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferInfo.size = size_t(w) * h * 4;
    bufferInfo.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo allocInfo{};
    allocInfo.usage = VMA_MEMORY_USAGE_GPU_TO_CPU;
    allocInfo.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;
    allocInfo.requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    allocInfo.preferredFlags = VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
    VmaAllocationInfo mapped{};
    VkBuffer buffer{};
    const auto result = vmaCreateBuffer(copy.allocator, &bufferInfo, &allocInfo, &buffer, &copy.allocation, &mapped);
    if (result != VK_SUCCESS) {
        if (result == VK_ERROR_DEVICE_LOST) _device->deviceLost = true;
        _recording.pop_back();
        CC_LOG_ERROR("Vulkan screen capture buffer allocation failed: %d", result);
        return nullptr;
    }
    copy.buffer = buffer;
    copy.mapped = static_cast<const uint8_t *>(mapped.pMappedData);
    if (!copy.mapped) {
        _recording.pop_back();
        CC_LOG_ERROR("Vulkan screen capture buffer is not mapped");
        return nullptr;
    }
    return &copy;
}

// Run on the primary graphics command stream, exactly where the renderer
// ordered this request. No extra submit, frame fence or present transition.
void CCVKScreenCapture::recordTarget(VkCommandBuffer cmd, const CCVKGPUTexture &texture,
                                     CCVKDevice::ScreenCapture consume) {
    const auto w = texture.width;
    const auto h = texture.height;
    const auto &access = texture.currentAccessTypes;
    if (!cmd || !w || !h || w > INT_MAX / 4 / h || _device->deviceLost || !texture.vkImage ||
        texture.swapchain || texture.samples != SampleCount::X1 || texture.format != Format::RGBA8 ||
        texture.mipLevels != 1 || texture.arrayLayers != 1 || access.empty() ||
        !hasAllFlags(texture.usage, TextureUsageBit::TRANSFER_SRC)) {
        CC_LOG_ERROR("Offscreen save: invalid source");
        return;
    }

    const auto transfer = THSVS_ACCESS_TRANSFER_READ;
    ThsvsImageBarrier begin{};
    begin.image = texture.vkImage;
    begin.srcQueueFamilyIndex = begin.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    begin.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    begin.prevAccessCount = static_cast<uint32_t>(access.size());
    begin.pPrevAccesses = access.data();
    begin.nextAccessCount = 1;
    begin.pNextAccesses = &transfer;
    VkImageMemoryBarrier barrier{};
    VkPipelineStageFlags from{}, to{};
    thsvsGetVulkanImageMemoryBarrier(begin, &from, &to, &barrier);
    if (barrier.oldLayout == VK_IMAGE_LAYOUT_UNDEFINED) {
        CC_LOG_ERROR("Offscreen save: missing attachment layout");
        return;
    }
    // Allocate everything before touching the command buffer. A later request
    // failing to allocate must leave earlier recorded buffers alive.
    auto *copy = prepare(w, h, false, std::move(consume));
    if (!copy) return;
    barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         0, 0, nullptr, 0, nullptr, 1, &barrier);
    VkBufferImageCopy region{};
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.imageExtent = {w, h, 1};
    vkCmdCopyImageToBuffer(cmd, texture.vkImage, barrier.newLayout, copy->buffer, 1, &region);

    // Restore the exact tracked layout for a later draw, LOAD or second save.
    std::swap(barrier.oldLayout, barrier.newLayout);
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    VkBufferMemoryBarrier host{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
    host.srcQueueFamilyIndex = host.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    host.buffer = copy->buffer;
    host.size = VkDeviceSize(w) * h * 4;
    host.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    host.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                         VK_PIPELINE_STAGE_ALL_COMMANDS_BIT | VK_PIPELINE_STAGE_HOST_BIT,
                         0, 0, nullptr, 1, &host, 1, &barrier);
}

void CCVKScreenCapture::submitted(bool accepted) {
    if (accepted)
        _pending.splice(_pending.end(), _recording);
    else
        _recording.clear();
}

void CCVKScreenCapture::cancelWait(bool all) {
    // A timeout cancels delivery, but the GPU may still be writing the buffer.
    for (auto &copy : _pending) {
        if (all || copy.slot == _device->curBackBufferIndex) {
            copy.cancelled = true;
            copy.consume = {}; // Report cancellation without waiting for the buffer to retire.
        }
    }
}

void CCVKScreenCapture::resolve(bool all) {
    // Slots retire in queue order. A full device wait can retire several slots.
    while (!_pending.empty()) {
        const auto &copy = _pending.front();
        if (!all && copy.slot != _device->curBackBufferIndex) break;
        if (copy.cancelled || _device->deviceLost) {
            _pending.pop_front();
            continue;
        }
        {
            std::lock_guard lock(_mutex);
            _ready.splice(_ready.end(), _pending, _pending.begin());
        }
        _wake.notify_one();
    }
}

void CCVKScreenCapture::run() {
    std::unique_lock lock(_mutex);
    for (;;) {
        _wake.wait(lock, [this] { return _stopping || !_ready.empty(); });
        if (_ready.empty()) return;
        auto &copy = _ready.front();
        lock.unlock();
        try {
            if (!_device->deviceLost)
                copy.consume(copy.mapped, copy.width, copy.height, copy.bgra, _device->deviceLost);
        } catch (const std::exception &error) {
            CC_LOG_ERROR("Screen capture failed: %s", error.what());
        } catch (...) {
            CC_LOG_ERROR("Screen capture failed");
        }
        // Release the delivery even on device loss or a writer exception. The
        // device thread may not acquire another frame to reap the GPU buffer.
        copy.consume = {};
        lock.lock();
        _done.splice(_done.end(), _ready, _ready.begin());
    }
}

void CCVKScreenCapture::reap() {
    {
        std::lock_guard lock(_mutex);
        _retiring.splice(_retiring.end(), _done);
    }
    _retiring.clear();
}

void CCVKScreenCapture::drain() {
    if (!_worker.joinable()) return;
    {
        std::lock_guard lock(_mutex);
        _stopping = true;
    }
    _wake.notify_one();
    _worker.join();
    reap();
}

} // namespace cc::gfx
