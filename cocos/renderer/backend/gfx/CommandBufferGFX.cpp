#include "CommandBufferGFX.h"
#include "BufferGFX.h"
#include "RenderPipelineGFX.h"
#include "DepthStencilStateGFX.h"
#include "ProgramGFX.h"
#include "2d/Camera.h"
#include "base/Macros.h"
#include "platform/PlatformMacros.h"
#include "base/EventDispatcher.h"
#include "base/Director.h"
#ifdef CC_PLATFORM_PC
#include "platform/desktop/RenderViewImpl-desktop.h"
#endif
#include "UtilsGFX.h"
#include "DeviceGFX.h"
#include "RenderTargetGFX.h"
#include "TextureGFX.h"
#include "renderer/backend/GraphicsInfo.h"
#include "renderer/backend/RenderTarget.h"
#include <algorithm>
#include <cmath>
#ifdef CC_USE_VULKAN
#include "base/Log.h"
#include "base/threading/MessageQueue.h"
#include "platform/Image.h"
#include <cstdlib>
#include <utility>
#endif

using namespace cc;

CC_BACKEND_BEGIN

namespace
{
gfx::Viewport screenCaptureViewport(const gfx::Texture& color)
{
    // The default camera viewport follows the window's framebuffer and resolution
    // policy. The command buffer viewport can still belong to an offscreen pass.
    const auto& viewport = Camera::getDefaultViewport();
    const auto left = std::max(viewport.x, 0);
    const auto top = std::max(viewport.y, 0);
    const auto right = std::min<int64_t>(int64_t{viewport.x} + viewport.w, color.getWidth());
    const auto bottom = std::min<int64_t>(int64_t{viewport.y} + viewport.h, color.getHeight());
    if (right <= left || bottom <= top)
        return {};

    gfx::Viewport area;
    area.left   = left;
    area.top    = top;
    area.width  = static_cast<uint32_t>(right - left);
    area.height = static_cast<uint32_t>(bottom - top);
    return area;
}
} // namespace

CommandBufferGFX::CommandBufferGFX()
{
    // get the primary command buffer
    _cb = gfx::Device::getInstance()->getCommandBuffer();
    // NOTE: when resizing, engine will pause/resume at anywhere
    _windowResizedListener = Director::getInstance()->getEventDispatcher()->addCustomEventListener(
        "renderview_window_resized", [this](EventCustom*) { _screenResized = true; });
    _windowResizedListener->retain();
    //
    _pstateInfoHash = XXH32_createState();
    DeviceGFX::registerCommandBuffer(this);
}

CommandBufferGFX::~CommandBufferGFX()
{
    DeviceGFX::unregisterCommandBuffer(this);
    if (_windowResizedListener)
    {
        Director::getInstance()->getEventDispatcher()->removeEventListener(_windowResizedListener);
        CC_SAFE_RELEASE_NULL(_windowResizedListener);
    }
    shutdownSurface();
    cleanResources();
    // NOTE: _renderPipeline belongs to Renderer
    _pstates.clear();
    _inputAssemblers.clear();
    XXH32_freeState(_pstateInfoHash);
}

void CommandBufferGFX::shutdownSurface()
{
    if (_surfaceClosed)
        return;
    detachSurface();
    collectGpuCompletions(true, true);
    _surfaceClosed = true;
    for (auto* swapchain : swapchains)
    {
        swapchain->releaseAcquiredDrawable();
        // Metal drains GPU work; Agent confirms actor destruction before returning.
        swapchain->destroy();
        delete swapchain;
    }
    swapchains.clear();
    _tmpTextures.clear();
    cleanResources();
}

bool CommandBufferGFX::beginFrame()
{
    collectGpuCompletions();
    if (_surfaceClosed || _surfaceDetached || hasSurfaceFailed())
        return false;

    auto* device = DeviceGFX::getInstance();
    auto* view = Director::getInstance()->getRenderView();
    if (!view)
        return false;
#ifdef CC_PLATFORM_PC
    // Desktop window events publish the current drawable's pixel extent before beginFrame.
    auto* desktopView = static_cast<RenderViewImpl*>(view);
    const auto outputSize = desktopView->getRenderFramebufferSize();
    if (!desktopView->isRenderSurfaceAvailable())
        return false;
    if (outputSize.width != device->getWidth() || outputSize.height != device->getHeight())
        _screenResized = true;
    if (!swapchains.empty() && (outputSize.width != swapchains[0]->getWidth() ||
                               outputSize.height != swapchains[0]->getHeight()))
        _screenResized = true;
#else
    const auto outputSize = view->getFrameSize();
#endif
    if (outputSize.width <= 0 || outputSize.height <= 0)
        return false;

    const auto vsyncMode = device->getVsync() ? gfx::VsyncMode::ON : gfx::VsyncMode::OFF;
    for (auto* swapchain : swapchains)
    {
        if (swapchain->getVSyncMode() != vsyncMode)
        {
            swapchain->setVSyncMode(vsyncMode);
            // Metal applies its layer properties directly at this ordered boundary.
            // Preserve recreation for the other backends' existing VSync contract.
            if (gfx::Device::getInstance()->getGfxAPI() != gfx::API::METAL)
                _screenResized = true;
        }
    }

    if (_screenResized)
    {
        if (!resizeSurface((uint32_t)outputSize.width, (uint32_t)outputSize.height))
            return false;
        DeviceGFX::setSwapchainInfo(device->getWindowHandle(), device->getVsync(),
            (uint32_t)outputSize.width, (uint32_t)outputSize.height, device->getNativeRenderSurface());
        _screenResized = false;
#ifdef CC_PLATFORM_PC
        for (auto* swapchain : swapchains)
        {
            if (swapchain->getWidth() != (uint32_t)outputSize.width ||
                swapchain->getHeight() != (uint32_t)outputSize.height)
            {
                _screenResized = true;
                return false;
            }
        }
#endif
    }

    if (swapchains.empty())
    {
        gfx::SwapchainInfo info;
        info.windowHandle = device->getWindowHandle();
        info.nativeRenderSurface = device->getNativeRenderSurface();
        info.vsyncMode = vsyncMode;
        info.width = device->getWidth();
        info.height = device->getHeight();
        if (!info.width || !info.height)
            return false;
        auto* swapchain = gfx::Device::getInstance()->createSwapchain(info);
        if (!swapchain || !swapchain->isSurfaceInitialized())
        {
            CCLOGERROR("GFX swapchain initialization failed; rendering is disabled for this surface.");
            if (swapchain)
            {
                _deviceLost = swapchain->getSurfaceStatus() == gfx::Swapchain::SurfaceStatus::DEVICE_LOST;
                if (_deviceLost)
                    resetGraphicsInfo(true);
                swapchain->destroy();
                delete swapchain;
            }
            _surfaceFailed = true;
            return false;
        }
        swapchains.push_back(swapchain);
    }

    const auto generationBeforeAcquire = swapchains[0]->getGeneration();
    gfx::Device::getInstance()->acquire(swapchains);
    // DeviceAgent publishes the native drawable result before encoding begins.
    if (!swapchains[0]->hasAcquiredDrawable())
    {
        _deviceLost = hasDeviceLost();
        swapchains[0]->releaseAcquiredDrawable();
        return false;
    }
    if (swapchains[0]->getGeneration() != generationBeforeAcquire)
        _currentFBO = nullptr;
    if (!_currentFBO)
        resetDefaultFBO();

    _cb->begin();
    _frameStarted = true;
    return true;
}

bool CommandBufferGFX::detachSurface()
{
    if (_surfaceClosed)
        return !hasSurfaceFailed();
    _surfaceDetached = true;
    if (_frameStarted)
    {
        if (_currentPass)
            endRenderPass();
        endFrame();
    }
    _deviceLost = hasDeviceLost();
    _currentFBO = nullptr;
    _usedFBOs.clear();
    _defaultRT.reset();
    bool detached = true;
    for (auto* swapchain : swapchains)
    {
        swapchain->releaseAcquiredDrawable();
        // The facade synchronizes the Agent and the backend drains GPU use.
        swapchain->destroySurface();
        _deviceLost = hasDeviceLost();
        const auto status = swapchain->getSurfaceStatus();
        if (status == gfx::Swapchain::SurfaceStatus::FAILED ||
            status == gfx::Swapchain::SurfaceStatus::SURFACE_LOST ||
            status == gfx::Swapchain::SurfaceStatus::DEVICE_LOST)
        {
            detached = false;
            _surfaceFailed = true;
        }
    }
    _defaultRTGeneration = 0;
    _currentFBOSize = {};
    _screenResized = false;
    return detached && !_deviceLost;
}

bool CommandBufferGFX::attachSurface(void* window, uint32_t width, uint32_t height)
{
    if (_surfaceClosed || !window || !width || !height || hasDeviceLost())
        return false;
    // Rebind is also an explicit retry after SurfaceFailed. Retire references
    // before any actor can replace the old attachments, even for the same pointer.
    if (!detachSurface())
        return false;
    _surfaceFailed = false;
    if (swapchains.empty())
    {
        gfx::SwapchainInfo info;
        info.windowHandle = window;
        info.width = width;
        info.height = height;
        info.vsyncMode = DeviceGFX::getInstance()->getVsync() ? gfx::VsyncMode::ON : gfx::VsyncMode::OFF;
        auto* swapchain = gfx::Device::getInstance()->createSwapchain(info);
        if (!swapchain || !swapchain->isSurfaceInitialized())
        {
            if (swapchain)
            {
                _deviceLost = swapchain->getSurfaceStatus() == gfx::Swapchain::SurfaceStatus::DEVICE_LOST;
                if (_deviceLost)
                    resetGraphicsInfo(true);
                swapchain->destroy();
                delete swapchain;
            }
            _surfaceFailed = true;
            return false;
        }
        swapchains.push_back(swapchain);
    }
    else
    {
        for (auto* swapchain : swapchains)
        {
            swapchain->createSurface(window);
            if (swapchain->isSurfaceInitialized())
                swapchain->resize(width, height, gfx::SurfaceTransform::IDENTITY);
            if (!swapchain->isSurfaceInitialized())
            {
                _surfaceFailed = true;
                _deviceLost = hasDeviceLost();
                detachSurface();
                return false;
            }
        }
    }
    _surfaceDetached = false;
    _screenResized = false;
    return true;
}

bool CommandBufferGFX::resizeSurface(uint32_t width, uint32_t height)
{
    if (_surfaceClosed || _surfaceDetached || hasDeviceLost() || _surfaceFailed)
        return false;
    if (_frameStarted)
    {
        if (_currentPass)
            endRenderPass();
        endFrame();
    }
    _currentFBO = nullptr;
    _usedFBOs.clear();
    _defaultRT.reset();
    _defaultRTGeneration = 0;
    bool ready = width && height;
    for (auto* swapchain : swapchains)
    {
        swapchain->resize(width, height, gfx::SurfaceTransform::IDENTITY);
        ready = swapchain->isSurfaceInitialized() && ready;
    }
    _deviceLost = hasDeviceLost();
    _screenResized = false;
    return ready;
}

bool CommandBufferGFX::hasDeviceLost() const
{
    const bool lost = _deviceLost || std::any_of(swapchains.begin(), swapchains.end(),
        [](const auto* swapchain) { return swapchain->getSurfaceStatus() == gfx::Swapchain::SurfaceStatus::DEVICE_LOST; });
    if (lost)
        resetGraphicsInfo(true);
    return lost;
}

bool CommandBufferGFX::hasSurfaceFailed() const
{
    if (_surfaceFailed || hasDeviceLost())
        return true;
    for (auto* swapchain : swapchains)
    {
        const auto status = swapchain->getSurfaceStatus();
        if (status == gfx::Swapchain::SurfaceStatus::SURFACE_LOST ||
            status == gfx::Swapchain::SurfaceStatus::DEVICE_LOST ||
            status == gfx::Swapchain::SurfaceStatus::FAILED)
            return true;
    }
    return false;
}

uint64_t CommandBufferGFX::getPresentCount() const
{
    uint64_t count = 0;
    for (auto* swapchain : swapchains)
        count += swapchain->getPresentCount();
    return count;
}

void CommandBufferGFX::beginRenderPass(const RenderTarget* renderTarget, const RenderPassDescriptor& descriptor)
{
    const auto rt = (const RenderTargetGFX*)renderTarget;
    // Resolve new or changed attachments before selecting and sizing the framebuffer.
    rt->update();
    const bool defaultTarget = rt->isDefault();
    uint32_t rtWidth = 0, rtHeight = 0;
    if (defaultTarget)
    {
        if (_defaultRT)
        {
            const auto& info = _defaultRT->getInfo();
            if (!info.colorTextures.empty() && info.colorTextures[0])
            {
                rtWidth = info.colorTextures[0]->getWidth();
                rtHeight = info.colorTextures[0]->getHeight();
            }
        }
        if (rtWidth == 0 || rtHeight == 0)
        {
            const auto fsize = Director::getInstance()->getRenderView()->getFrameSize();
            rtWidth = (uint32_t)fsize.width;
            rtHeight = (uint32_t)fsize.height;
        }
    }
    else
    {
        auto& info = rt->getInfo();
        if (info.colorTextures.empty() || info.colorTextures[0] == nullptr)
        {
            _skipCurrentRenderPass = true;
            return;
        }
        const auto tex = info.colorTextures[0];
        rtWidth = tex->getWidth();
        rtHeight = tex->getHeight();
    }
    // skip
    if (rtWidth == 0 || rtHeight == 0)
    {
        _skipCurrentRenderPass = true;
        _currentPass = nullptr;
        return;
    }
    auto clearFlags = gfx::ClearFlagBit::NONE;
    if (bitmask::any(descriptor.flags.clear, TargetBufferFlags::COLOR))
        clearFlags |= gfx::ClearFlagBit::COLOR;
    if (bitmask::any(descriptor.flags.clear, TargetBufferFlags::DEPTH))
        clearFlags |= gfx::ClearFlagBit::DEPTH;
    if (bitmask::any(descriptor.flags.clear, TargetBufferFlags::STENCIL))
        clearFlags |= gfx::ClearFlagBit::STENCIL;
    // NOTE: color is always required
    if (defaultTarget)
    {
        if (!swapchains.empty() && swapchains[0]->getGeneration() != _defaultRTGeneration)
        {
            resetDefaultFBO();
        }
        _currentFBO = _defaultRT->getFramebuffer(clearFlags);
    }
    else
    {
        _currentFBO = rt->getFramebuffer(clearFlags);
    }
    _currentFBOSize.width  = rtWidth;
    _currentFBOSize.height = rtHeight;
    _usedFBOs.pushBack(_currentFBO);

    // NOTE: (x,y) is left-bottom in opengl, but left-top in vulkan
    gfx::Rect rect;
    rect.x      = _viewPort.left;
    rect.y      = _viewPort.top;
    rect.width  = _viewPort.width;
    rect.height = _viewPort.height;
#if defined(CC_PLATFORM_PC) || (CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID)
    // The window clear also initializes pixels outside the camera viewport.
    if (defaultTarget && bitmask::any(descriptor.flags.clear, TargetBufferFlags::COLOR))
        rect = {0, 0, rtWidth, rtHeight};
#endif
    /*
    if (clearFlags != gfx::ClearFlagBit::NONE && _scissorEnabled)
    {
        const auto left = std::max(_viewPort.left, _scissorRect.x);
        const auto top = std::max(_viewPort.top, _scissorRect.y);
        const auto right = std::min(_viewPort.left + _viewPort.width, _scissorRect.x + _scissorRect.width);
        const auto bottom = std::min(_viewPort.top + _viewPort.height, _scissorRect.y + _scissorRect.height);
        print("viewport=%d,%d,%d,%d | scissor=%d,%d,%d,%d",
            _viewPort.left, _viewPort.top, _viewPort.width, _viewPort.height,
            _scissorRect.x, _scissorRect.y, _scissorRect.width, _scissorRect.height
        );
    }
    */
    // clamp to avoid error
    rect.x      = std::clamp(rect.x, 0, (int)_currentFBOSize.width);
    rect.y      = std::clamp(rect.y, 0, (int)_currentFBOSize.height);
    rect.width  = std::min((int)rect.width, (int)_currentFBOSize.width - rect.x);
    rect.height = std::min((int)rect.height, (int)_currentFBOSize.height - rect.y);

    if (rect.width == 0 || rect.height == 0)
    {
        _skipCurrentRenderPass = true;
        _currentPass = nullptr;
        // _currentFBO is set but not used
        return;
    }
    _skipCurrentRenderPass = false;

    const auto& clearColor = descriptor.clearColorValue;
    gfx::Color color;
    color.x = clearColor[0];
    color.y = clearColor[1];
    color.z = clearColor[2];
    color.w = clearColor[3];

    CC_ASSERT(_currentFBO);

    // must be the same
    _currentPass = _currentFBO->getRenderPass();

    // rect will be both viewport and scissor
    // NOTE: in vulkan, viewport of the whole render pass is decided here
    _cb->beginRenderPass(
        _currentPass, _currentFBO, rect, {color}, descriptor.clearDepthValue, (int)descriptor.clearStencilValue);
}

void CommandBufferGFX::setRenderPipeline(RenderPipeline* renderPipeline)
{
    _renderPipeline = static_cast<RenderPipelineGFX*>(renderPipeline);
}

void CommandBufferGFX::setViewport(int x, int y, unsigned int w, unsigned int h)
{
    _viewPort.left   = x;
    _viewPort.top    = y;
    _viewPort.width  = w;
    _viewPort.height = h;
    // NOTE: flip viewport will cause error on validation layer, so we flip through projection
    _cb->setViewport(_viewPort);
}

void CommandBufferGFX::setCullMode(CullMode mode)
{
    _cullMode = mode;
}

void CommandBufferGFX::setWinding(Winding winding)
{
    _pstateinfo.rasterizerState.isFrontFaceCCW = winding == Winding::COUNTER_CLOCK_WISE ? 1 : 0;
}

void CommandBufferGFX::setIndexBuffer(Buffer* buffer)
{
    CC_ASSERT(buffer);
    if (!buffer || _indexBuffer == buffer)
        return;
    _indexBuffer = static_cast<BufferGFX*>(buffer);
}

void CommandBufferGFX::setVertexBuffer(Buffer* buffer)
{
    CC_ASSERT(buffer);
    if (!buffer || _vertexBuffer == buffer)
        return;
    _vertexBuffer = static_cast<BufferGFX*>(buffer);
}

void CommandBufferGFX::setProgramState(ProgramState* programState)
{
    _programState = programState;
}

void CommandBufferGFX::drawArrays(PrimitiveType primitiveType, std::size_t start, std::size_t count, bool wireframe)
{
    if (_screenResized || _skipCurrentRenderPass)
        return;
    if (!wireframe)
    {
        _pstateinfo.primitive                   = UtilsGFX::toPrimitiveType(primitiveType);
        _pstateinfo.rasterizerState.polygonMode = gfx::PolygonMode::FILL;
    }
    else
    {
        _pstateinfo.primitive                   = gfx::PrimitiveMode::LINE_LIST;
        _pstateinfo.rasterizerState.polygonMode = gfx::PolygonMode::LINE;
    }
    gfx::DrawInfo dinfo;
    dinfo.vertexCount = count;
    dinfo.firstVertex = start;
    prepareDrawing(false, dinfo);
    cleanResources();
}

void CommandBufferGFX::drawElements(
    PrimitiveType primitiveType, IndexFormat indexType, std::size_t count, std::size_t offset, bool wireframe)
{
    if (_screenResized || _skipCurrentRenderPass)
        return;
    if (!wireframe)
    {
        _pstateinfo.primitive                   = UtilsGFX::toPrimitiveType(primitiveType);
        _pstateinfo.rasterizerState.polygonMode = gfx::PolygonMode::FILL;
    }
    else
    {
        _pstateinfo.primitive                   = gfx::PrimitiveMode::LINE_LIST;
        _pstateinfo.rasterizerState.polygonMode = gfx::PolygonMode::LINE;
    }
    gfx::DrawInfo dinfo;
    dinfo.indexCount = count;
    dinfo.firstIndex = offset / _indexBuffer->getHandler()->getStride();
    prepareDrawing(true, dinfo, indexType);
    cleanResources();
}

void CommandBufferGFX::endRenderPass()
{
    if (!_skipCurrentRenderPass)
        _cb->endRenderPass();
    _skipCurrentRenderPass = false;

    _currentPass  = nullptr;
    _vertexBuffer = nullptr;
    _indexBuffer  = nullptr;
    _programState = nullptr;
}

#ifdef CC_USE_VULKAN
namespace
{
// Image owns the packed buffer. Keep the mapped readback alive only until
// this worker callback returns, without making an intermediate RGBA copy.
class ScreenImage final : public Image
{
public:
    bool save(const uint8_t* src, uint32_t width, uint32_t height, bool bgra,
              const std::atomic_bool& deviceLost, const std::string& path)
    {
        _width = width;
        _height = height;
        _pixelFormat = PixelFormat::RGB8;
        _dataLen = size_t(width) * height * 3;
        _data = static_cast<uint8_t*>(std::malloc(_dataLen));
        if (!_data)
        {
            CC_LOG_ERROR("Could not allocate screenshot pixels for %s", path.c_str());
            return false;
        }
        auto* dst = _data;
        for (size_t i = 0, n = size_t(width) * height; i < n; ++i, src += 4, dst += 3)
        {
            dst[0] = src[bgra ? 2 : 0];
            dst[1] = src[1];
            dst[2] = src[bgra ? 0 : 2];
        }
        if (deviceLost)
            return false;
        const bool saved = saveToFile(path);
        if (!saved)
            CC_LOG_ERROR("Could not save screenshot to %s", path.c_str());
        return saved;
    }
};
} // namespace

void CommandBufferGFX::captureScreenToFile(std::shared_ptr<cc::detail::ScreenFile> file)
{
    if (!_frameStarted || _currentPass || swapchains.empty() || !file || file->path.empty())
    {
        CC_LOG_ERROR("No active frame or file for screen capture.");
        return;
    }
    _screenCapture = std::move(file);
}

void CommandBufferGFX::drainScreenCaptures()
{
    _screenCapture.reset();
    auto* vk = gfx::CCVKDevice::getInstance();
    if (!vk)
        return;
    if (auto* agent = gfx::DeviceAgent::getInstance())
    {
        auto* messages = agent->getMessageQueue();
        ENQUEUE_MESSAGE_1(messages, DrainScreenCaptures, device, vk, { device->drainScreenCaptures(); });
        messages->kickAndWait();
    }
    else
        vk->drainScreenCaptures();
}
#endif

void CommandBufferGFX::endFrame()
{
    if (!_frameStarted)
        return;
    _frameStarted = false;
    CC_ASSERT(!_currentPass);
    _cb->end();
    auto* device = gfx::Device::getInstance();
    device->flushCommands({_cb});
#ifdef CC_USE_VULKAN
    // Queue the copy after drawing and before the same frame's queue submission.
    if (_screenCapture)
    {
        try
        {
            gfx::CCVKDevice::ScreenCapture save =
                [file = std::move(_screenCapture)](const uint8_t* src, uint32_t w, uint32_t h, bool bgra,
                                                  const std::atomic_bool& lost) {
                    ScreenImage image;
                    file->finish(image.save(src, w, h, bgra, lost, file->path));
                };
            auto* vk = gfx::CCVKDevice::getInstance();
            const auto* swapchain = swapchains.front();
            const auto generation = swapchain->getGeneration();
            const auto viewport = screenCaptureViewport(*swapchain->getColorTexture());
            if (auto* agent = gfx::DeviceAgent::getInstance())
            {
                ENQUEUE_MESSAGE_4(agent->getMessageQueue(), RecordScreenCapture,
                                  device, vk, area, viewport, version, generation, consume, std::move(save),
                                  { device->recordScreenCapture(area, version, std::move(consume)); });
            }
            else
                vk->recordScreenCapture(viewport, generation, std::move(save));
        }
        catch (const std::bad_alloc&)
        {
            CC_LOG_ERROR("Could not enqueue the screenshot request.");
        }
    }
#endif
    device->getQueue()->submit({_cb});
    if (!_recordedResources.lifetimes.empty() || !_recordedResources.textures.empty())
    {
        _recordedResources.completed = std::make_shared<std::atomic_bool>(false);
        device->markGpuCompletion(_recordedResources.completed);
        _inFlightResources.push_back(std::move(_recordedResources));
        _recordedResources = {};
    }
    // present will wait
    device->present();
    _usedProgramStates.clear();
    collectGpuCompletions();

    // Keep this frame's assemblers through the next command flush.
    for (auto it = _inputAssemblers.begin(); it != _inputAssemblers.end();)
    {
        if (!it->second.used)
            it = _inputAssemblers.erase(it);
        else
        {
            it->second.used = false;
            ++it;
        }
    }

    _currentFBO = _defaultRT->getFramebuffer();
    _tmpTextures.clear();
    _usedFBOs.clear();
}

bool CommandBufferGFX::canUploadTexture(TextureBackend* texture, uint32_t x, uint32_t y,
                                       uint32_t width, uint32_t height, size_t byteCount)
{
    auto* device = gfx::Device::getInstance();
    if (!texture || !device || device->getGfxAPI() == gfx::API::UNKNOWN || _surfaceClosed ||
        _surfaceDetached || hasSurfaceFailed() || !width || !height || x >= texture->getWidth() ||
        y >= texture->getHeight() || width > texture->getWidth() - x || height > texture->getHeight() - y)
        return false;

    auto* texture2d = dynamic_cast<Texture2DGFX*>(texture);
    auto* target = texture2d ? texture2d->prepareForUpload() : UtilsGFX::getTexture(texture);
    return target && target->getInfo().type == gfx::TextureType::TEX2D &&
           gfx::hasAllFlags(target->getInfo().usage, gfx::TextureUsageBit::TRANSFER_DST) &&
           !gfx::GFX_FORMAT_INFOS[gfx::toNumber(target->getFormat())].isCompressed &&
           gfx::formatSize(target->getFormat(), width, height, 1) == byteCount;
}

bool CommandBufferGFX::encodeTextureUploads(TextureBackend* texture, std::span<const TextureCopyRegion> regions)
{
    if (!_frameStarted || _currentPass || hasDeviceLost())
        return false;

    auto* target = UtilsGFX::getTexture(texture);
    if (!target)
        return false;
    gfx::BufferTextureCopyList copies;
    gfx::BufferDataList buffers;
    copies.reserve(regions.size());
    buffers.reserve(regions.size());
    for (const auto& region : regions)
    {
        auto& copy = copies.emplace_back();
        copy.texOffset.x = static_cast<int32_t>(region.x);
        copy.texOffset.y = static_cast<int32_t>(region.y);
        copy.texExtent = {region.width, region.height, 1};
        buffers.push_back(region.pixels);
    }
    _cb->copyBuffersToTexture(buffers, target, copies);
    _recordedResources.textures.emplace_back(texture);
    return true;
}

void CommandBufferGFX::keepAliveForSubmission(std::shared_ptr<void> lifetime)
{
    if (lifetime)
        _recordedResources.lifetimes.push_back(std::move(lifetime));
}

void CommandBufferGFX::collectGpuCompletions(bool poll, bool wait)
{
    if (_inFlightResources.empty())
        return;
    if (auto* device = gfx::Device::getInstance(); poll && device)
        device->pollGpuCompletions(wait);
    std::erase_if(_inFlightResources, [](const auto& submission) {
        return submission.completed->load(std::memory_order_acquire);
    });
}

void CommandBufferGFX::setDepthStencilState(DepthStencilState* depthStencilState)
{
    _depthStencilStateGFX = dynamic_cast<DepthStencilStateGFX*>(depthStencilState);
    CC_ASSERT(_depthStencilStateGFX);
}

void CommandBufferGFX::updateDepthStencilState(const DepthStencilDescriptor& descriptor)
{
    CC_ASSERT(_depthStencilStateGFX);
    _depthStencilStateGFX->update(descriptor);
}

void CommandBufferGFX::updatePipelineState(const RenderTarget* rt, const PipelineDescriptor& descriptor)
{
    if (_skipCurrentRenderPass)
        return;
    _renderPipeline->update(rt, descriptor);
}

void CommandBufferGFX::setLineWidth(float lineWidth)
{
    _lineWidth = std::isfinite(lineWidth) && lineWidth > 0.f ? lineWidth : 1.f;
}

void CommandBufferGFX::setScissorRect(bool isEnabled, float x, float y, float width, float height)
{
    _scissorEnabled = isEnabled;
    gfx::Rect rect;
    if (isEnabled)
    {
        const auto& caps = gfx::Device::getInstance()->getCapabilities();
        if (_currentFBO && caps.screenSpaceSignY < 0.0f)
        {
            // The renderer uses a bottom-left origin for scissor rectangles.
            y = _currentFBOSize.height - y - height;
        }
        // clamp to avoid error
        const int32_t fboW = static_cast<int32_t>(_currentFBOSize.width);
        const int32_t fboH = static_cast<int32_t>(_currentFBOSize.height);
        rect.x      = std::clamp((int32_t)x, 0, fboW);
        rect.y      = std::clamp((int32_t)y, 0, fboH);
        rect.width  = (uint32_t)std::clamp((int32_t)width, 0, fboW - rect.x);
        rect.height = (uint32_t)std::clamp((int32_t)height, 0, fboH - rect.y);
    }
    else
    {
        // Vulkan still requires a valid scissor when the engine disables its
        // logical scissor test. An arbitrary large rectangle can exceed the
        // native device limits; the full current attachment is the valid bound.
        rect.width = _currentFBOSize.width;
        rect.height = _currentFBOSize.height;
    }
    _scissorRect = rect;
    _cb->setScissor(rect);
}

void CommandBufferGFX::readPixels(RenderTarget* rt, std::function<void(const PixelBufferDescriptor&)> callback)
{
    PixelBufferDescriptor pbd;
    gfx::Texture* tex;
    gfx::BufferTextureCopy copy;
    if (rt->isDefaultRenderTarget())
    {
        // An earlier after-draw listener may have detached the window.
        if (!_defaultRT || _defaultRT->getInfo().colorTextures.empty() || !_defaultRT->getInfo().colorTextures[0])
        {
            if (callback)
                callback(PixelBufferDescriptor{});
            return;
        }
        tex = _defaultRT->getInfo().colorTextures[0];
        const auto api = gfx::Device::getInstance()->getGfxAPI();
        if (api == gfx::API::METAL || api == gfx::API::GLES3)
        {
            if (!_frameStarted || _currentPass)
            {
                if (callback)
                    callback(PixelBufferDescriptor{});
                return;
            }
            // The device readback waits on the main queue. Replay this frame's
            // separate draw queue first, before the GL read or Metal blit.
            gfx::Device::getInstance()->flushCommands({_cb});
        }
        const auto viewport = screenCaptureViewport(*tex);
        if (!viewport.width || !viewport.height)
        {
            if (callback)
                callback(PixelBufferDescriptor{});
            return;
        }
        copy.texOffset.x      = viewport.left;
        copy.texOffset.y      = viewport.top;
        copy.texExtent.width  = viewport.width;
        copy.texExtent.height = viewport.height;
    }
    else
    {
        // read from attachment 0
        tex = UtilsGFX::getTexture(rt->_color[0].texture);
        CC_ASSERT(tex);
        copy.texOffset.x      = 0;
        copy.texOffset.y      = 0;
        copy.texExtent.width  = tex->getWidth();
        copy.texExtent.height = tex->getHeight();
    }
    const auto size = gfx::formatSize(tex->getFormat(), copy.texExtent.width, copy.texExtent.height, 1);
    pbd._data.resize(size);
    pbd._width                 = copy.texExtent.width;
    pbd._height                = copy.texExtent.height;
    gfx::BufferSrcList buffers = {pbd._data.data()};
    const bool copied = gfx::Device::getInstance()->copyTextureToBuffers(tex, buffers, {copy});
    if (!copied)
    {
        if (callback)
            callback(PixelBufferDescriptor{});
        return;
    }
    if (callback)
        callback(pbd);
}

void CommandBufferGFX::prepareDrawing(bool useIndex, const gfx::DrawInfo& drawInfo, IndexFormat indexType)
{
    // Keep each recorded state's resources through the gfx agent's command flush.
    // Take the share before uniform callbacks can replace the submitting owner's state.
    _usedProgramStates.try_emplace(_programState, _programState);
    // Intern by value. Both pipeline and input assembler can use the stable
    // address of the immutable entry, even when a ProgramState edits its layout.
    const auto& attributes = getAttributesFromProgramState(_programState);
    _pstateinfo.inputState.attributes = attributes;
    const auto* layout = &attributes;
    // Keep the requested width out of the pipeline cache key.
    const auto primitive = _pstateinfo.primitive;
    const bool drawLines = primitive == gfx::PrimitiveMode::LINE_LIST || primitive == gfx::PrimitiveMode::LINE_STRIP ||
                           primitive == gfx::PrimitiveMode::LINE_LOOP;
    _pstateinfo.dynamicStates = drawLines ? gfx::DynamicStateFlagBit::LINE_WIDTH : gfx::DynamicStateFlagBit::NONE;

    const auto& program = _renderPipeline->getProgram();
    _pstateinfo.shader  = program->getHandler();
    CC_ASSERT(_currentPass);  // between 'beginRenderPass' and 'endRenderPass'
    _pstateinfo.renderPass = _currentPass;

    setUniforms(program);

    // Set depth/stencil state.
    if (_depthStencilStateGFX)
    {
        _depthStencilStateGFX->apply(&_pstateinfo, _stencilReferenceValueFront, _stencilReferenceValueBack);
    }
    else
    {
        DepthStencilStateGFX::reset(&_pstateinfo);
    }

    // Set cull mode.
    _pstateinfo.rasterizerState.cullMode = UtilsGFX::toCullMode(_cullMode);
    _pstateinfo.pipelineLayout           = program->getDefaultPipelineLayout();
    // put states in _renderPipeline into _pstateinfo
    _renderPipeline->doUpdate(&_pstateinfo);

    XXH32_reset(_pstateInfoHash, 0);
    // for _pstateinfo.inputState.attributes
    XXH32_update(_pstateInfoHash, &layout, sizeof(layout));
    // merge continous members
    XXH32_update(_pstateInfoHash, &_pstateinfo.shader, sizeof(void*) * 3);
    XXH32_update(
        _pstateInfoHash,
        &_pstateinfo.rasterizerState,
        sizeof(_pstateinfo.rasterizerState) + sizeof(_pstateinfo.depthStencilState));
    XXH32_update(
        _pstateInfoHash,
        &_pstateinfo.blendState,
        sizeof(_pstateinfo.blendState.isA2C) + sizeof(_pstateinfo.blendState.isIndepend) +
            sizeof(_pstateinfo.blendState.blendColor));
    XXH32_update(_pstateInfoHash, _pstateinfo.blendState.targets.data(), sizeof(gfx::BlendTarget));
    XXH32_update(
        _pstateInfoHash,
        &_pstateinfo.primitive,
        sizeof(_pstateinfo.primitive) + sizeof(_pstateinfo.dynamicStates) + sizeof(_pstateinfo.bindPoint) +
            sizeof(_pstateinfo.subpass));
    const auto pstateKey = XXH32_digest(_pstateInfoHash);
    if (const auto it = _pstates.find(pstateKey); it != _pstates.end())
    {
        _cb->bindPipelineState(it->second);
    }
    else
    {
        const auto pstate = gfx::Device::getInstance()->createPipelineState(_pstateinfo);
        _pstates.insert(pstateKey, pstate);
        _cb->bindPipelineState(pstate);
    }

    // draw(DrawInfo) supplies the range independently of the input assembler.
    // Use the hash only to narrow the search, including when a layout address is reused.
    auto* vertex = _vertexBuffer->getHandler();
    auto* index  = useIndex ? _indexBuffer->getHandler() : nullptr;
    const void* bindings[] = {layout, vertex, index};
    const auto iaKey = XXH32(bindings, sizeof(bindings), static_cast<uint32_t>(indexType));
    const auto [first, last] = _inputAssemblers.equal_range(iaKey);
    auto it = std::find_if(first, last, [&](const auto& entry) {
        const auto& cached = entry.second;
        if (cached.vertex.get() != vertex || cached.index.get() != index || cached.indexType != indexType)
            return false;
        const auto& bound = cached.assembler->getAttributes();
        return std::equal(bound.begin(), bound.end(), attributes.begin(), attributes.end(),
                          [](const gfx::Attribute& a, const gfx::Attribute& b) {
            return a.name == b.name && a.format == b.format && a.isNormalized == b.isNormalized &&
                   a.stream == b.stream && a.isInstanced == b.isInstanced && a.location == b.location &&
                   a.offset == b.offset && a.stride == b.stride;
        });
    });
    if (it == last)
    {
        gfx::InputAssemblerInfo info;
        info.attributes = attributes;
        info.vertexBuffers.push_back(vertex);
        info.indexBuffer = index;
        auto* assembler = gfx::Device::getInstance()->createInputAssembler(info);
        it = _inputAssemblers.emplace(iaKey, CachedInputAssembler{vertex, index, assembler, indexType, true});
    }
    it->second.used = true;
    _cb->bindInputAssembler(it->second.assembler);
    if (drawLines)
        _cb->setLineWidth(_lineWidth);
    _cb->draw(drawInfo);
}

size_t CommandBufferGFX::LayoutHash::operator()(const VertexLayout& layout) const
{
    // Attribute maps have no iteration order. Equality resolves hash collisions.
    size_t hash = layout.getStride();
    for (const auto& [name, attr] : layout.getAttributes())
    {
        uint64_t field = std::hash<std::string>{}(name);
        ccstd::hash_combine(field, attr.index);
        ccstd::hash_combine(field, attr.offset);
        ccstd::hash_combine(field, static_cast<uint32_t>(attr.format));
        ccstd::hash_combine(field, attr.needToBeNormallized);
        hash ^= static_cast<size_t>(field);
    }
    return hash;
}

const gfx::AttributeList& CommandBufferGFX::getAttributesFromProgramState(ProgramState* state)
{
    if (const auto* layout = state->getVertexLayout(); layout && layout->isValid())
    {
        auto [it, inserted] = _attributeLists.try_emplace(*layout);
        if (inserted)
            it->second = generateAttributeList(*layout);
        if (!it->second.empty())
            return it->second;
    }
    return _renderPipeline->getProgram()->getHandler()->getAttributes();
}

gfx::AttributeList CommandBufferGFX::generateAttributeList(const VertexLayout& layout)
{
    if (layout.getStride() > UINT32_MAX)
        return {};
    gfx::AttributeList attributes;
    attributes.reserve(layout.getAttributes().size());
    for (const auto& [name, attr] : layout.getAttributes())
    {
        // Locations may have holes when the shader omits an input.
        if (attr.index > UINT32_MAX || attr.offset >= layout.getStride())
            return {};
        gfx::Attribute a;
        a.name = name;
        a.location = static_cast<uint32_t>(attr.index);
        a.format = UtilsGFX::toAttributeType(attr.format);
        a.isNormalized = attr.needToBeNormallized;
        a.offset = static_cast<uint32_t>(attr.offset);
        a.stride = static_cast<uint32_t>(layout.getStride());
        attributes.emplace_back(std::move(a));
    }
    std::sort(attributes.begin(), attributes.end(), [](const auto& a, const auto& b) {
        return a.offset == b.offset ? a.location < b.location : a.offset < b.offset;
    });
    return attributes;
}

void CommandBufferGFX::setUniforms(ProgramGFX* program)
{
    if (!_programState)
        return;

    for (auto& cb : _programState->getCallbackUniforms())
    {
        if (cb.second)
        {
            cb.second(_programState, cb.first);
        }
        else
        {
            CC_ASSERT(false);
        }
    }

    auto stateGFX = program->getState(_programState);
    CC_ASSERT(stateGFX);
    auto ds = stateGFX->getDescriptorSet();
    stateGFX->bindBuffers(0);
    stateGFX->bindTextures(0);
    ds->update();

    _cb->bindDescriptorSet(0, ds);
}

void CommandBufferGFX::cleanResources()
{
    _indexBuffer  = nullptr;
    _vertexBuffer = nullptr;
    _programState = nullptr;
}

void CommandBufferGFX::resetDefaultFBO()
{
    _defaultRT.reset();
    // this is the only one real instance
    _defaultRT = RenderTargetGFX::createDefault(swapchains.empty() ? nullptr : swapchains[0]);
    _defaultRTGeneration = swapchains.empty() ? 0 : swapchains[0]->getGeneration();
    _currentFBO = _defaultRT->getFramebuffer(gfx::ClearFlagBit::ALL);
    _usedFBOs.pushBack(_currentFBO);
}

CC_BACKEND_END
