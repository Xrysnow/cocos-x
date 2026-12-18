#pragma once

#include "VKDevice.h"
#include "VKGPUObjects.h"
#include <condition_variable>
#include <list>
#include <mutex>
#include <thread>

namespace cc::gfx {

// One queue per Vulkan device. The device thread owns every Vulkan call.
// Only fence-confirmed copies cross to the worker, in submission order.
class CCVKScreenCapture final {
public:
    explicit CCVKScreenCapture(CCVKGPUDevice *device) : _device(device) {}
    ~CCVKScreenCapture();

    void record(CCVKGPUTransportHub *hub, const CCVKGPUSwapchain &chain, const Viewport &area,
                CCVKDevice::ScreenCapture consume);
    void recordTarget(VkCommandBuffer cmd, const CCVKGPUTexture &texture, CCVKDevice::ScreenCapture consume);
    void submitted(bool accepted);
    void cancelWait(bool all);
    void resolve(bool all);
    void reap();
    void drain();

private:
    struct Copy {
        Copy() = default;
        Copy(const Copy &) = delete;
        ~Copy();

        VmaAllocator allocator{};
        VmaAllocation allocation{};
        VkBuffer buffer{};
        const uint8_t *mapped{};
        uint32_t width{};
        uint32_t height{};
        uint32_t slot{};
        bool bgra{};
        bool cancelled{};
        CCVKDevice::ScreenCapture consume;
    };

    Copy *prepare(uint32_t width, uint32_t height, bool bgra, CCVKDevice::ScreenCapture consume);
    void run();
    CCVKGPUDevice *_device;
    std::list<Copy> _recording;
    std::list<Copy> _pending;
    std::list<Copy> _retiring;
    std::mutex _mutex;
    std::condition_variable _wake;
    std::thread _worker;
    std::list<Copy> _ready;
    std::list<Copy> _done;
    bool _stopping{false};
};

} // namespace cc::gfx
