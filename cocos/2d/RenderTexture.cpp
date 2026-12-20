/****************************************************************************
Copyright (c) 2009      Jason Booth
Copyright (c) 2010-2012 cocos2d-x.org
Copyright (c) 2013-2016 Chukong Technologies Inc.
Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
Copyright (c) 2022 Bytedance Inc.

https://axmolengine.github.io/

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
****************************************************************************/
#include "2d/RenderTexture.h"

#include "base/ccUtils.h"
#include "platform/FileUtils.h"
#include "platform/FileUtilsDirectory.h"
#include "base/EventType.h"
#include "renderer/backend/GraphicsInfo.h"
#include "base/Director.h"
#include "base/EventListenerCustom.h"
#include "base/EventDispatcher.h"
#include "renderer/Renderer.h"
#include "renderer/Capture.h"
#include "2d/Camera.h"
#include "renderer/TextureCache.h"
#include "renderer/backend/Device.h"
#include "renderer/backend/Texture.h"
#include "renderer/backend/RenderTarget.h"
#include "gfx-base/GFXDevice.h"
#if defined(CC_USE_VULKAN) || defined(CC_USE_METAL) || defined(CC_USE_GLES3)
#include "base/Log.h"
#include "gfx-base/GFXCommandBuffer.h"
#include "renderer/backend/PixelBufferDescriptor.h"
#include "renderer/backend/gfx/UtilsGFX.h"
#include <atomic>
#include <list>
#endif

NS_CC_BEGIN

// implementation RenderTexture
RenderTexture::RenderTexture()
{
#if CC_ENABLE_CACHE_TEXTURE_DATA
    // Listen this event to save render texture before come to background.
    // Then it can be restored after coming to foreground on Android.
    auto toBackgroundListener =
        EventListenerCustom::create(EVENT_COME_TO_BACKGROUND, CC_CALLBACK_1(RenderTexture::listenToBackground, this));
    _eventDispatcher->addEventListenerWithSceneGraphPriority(toBackgroundListener, this);

    auto toForegroundListener =
        EventListenerCustom::create(EVENT_COME_TO_FOREGROUND, CC_CALLBACK_1(RenderTexture::listenToForeground, this));
    _eventDispatcher->addEventListenerWithSceneGraphPriority(toForegroundListener, this);
#endif
}

RenderTexture::~RenderTexture()
{
    CC_SAFE_RELEASE(_renderTarget);
    CC_SAFE_RELEASE(_sprite);
    CC_SAFE_RELEASE(_depthStencilTexture);
}

void RenderTexture::listenToBackground(EventCustom* /*event*/)
{
    // We have not found a way to dispatch the enter background message before the texture data are destroyed.
    // So we disable this pair of message handler at present.
#if CC_ENABLE_CACHE_TEXTURE_DATA
    // to get the rendered texture data
    auto func = [this](cc::IntrusivePtr<Image> uiTextureImage) {
        if (uiTextureImage)
        {
            _UITextureImage = std::move(uiTextureImage);
            const Vec2& s = _texture2D->getContentSizeInPixels();
            VolatileTextureMgr::addDataTexture(_texture2D, _UITextureImage->getData(), s.width * s.height * 4,
                                               backend::PixelFormat::RGBA8, s);
        }
        else
        {
            CCLOG("Cache rendertexture failed!");
        }
    };
    newImage(std::move(func), false);

#endif
}

void RenderTexture::listenToForeground(EventCustom* /*event*/)
{
#if CC_ENABLE_CACHE_TEXTURE_DATA
    const Vec2& s = _texture2D->getContentSizeInPixels();
    // TODO new-renderer: field _depthAndStencilFormat removal
    //    if (_depthAndStencilFormat != 0)
    //    {
    //        setupDepthAndStencil(s.width, s.height);
    //    }

    _texture2D->setAntiAliasTexParameters();
#endif
}

cc::IntrusivePtr<RenderTexture> RenderTexture::create(int w, int h, backend::PixelFormat eFormat, bool sharedRenderTarget)
{
    cc::IntrusivePtr ret{new RenderTexture()};

    if (ret->initWithWidthAndHeight(w, h, eFormat, sharedRenderTarget))
    {
        return ret;
    }
    return nullptr;
}

cc::IntrusivePtr<RenderTexture> RenderTexture::create(int w, int h, backend::PixelFormat eFormat, PixelFormat uDepthStencilFormat, bool sharedRenderTarget)
{
    cc::IntrusivePtr ret{new RenderTexture()};

    if (ret->initWithWidthAndHeight(w, h, eFormat, uDepthStencilFormat, sharedRenderTarget))
    {
        return ret;
    }
    return nullptr;
}

cc::IntrusivePtr<RenderTexture> RenderTexture::create(int w, int h, bool sharedRenderTarget)
{
    cc::IntrusivePtr ret{new RenderTexture()};

    if (ret->initWithWidthAndHeight(w, h, backend::PixelFormat::RGBA8, PixelFormat::NONE, sharedRenderTarget))
    {
        return ret;
    }
    return nullptr;
}

bool RenderTexture::initWithWidthAndHeight(int w, int h, backend::PixelFormat eFormat, bool sharedRenderTarget)
{
    return initWithWidthAndHeight(w, h, eFormat, PixelFormat::NONE, sharedRenderTarget);
}

bool RenderTexture::initWithWidthAndHeight(int w,
                                           int h,
                                           backend::PixelFormat format,
                                           PixelFormat depthStencilFormat,
                                           bool sharedRenderTarget)
{
    CCASSERT(format != backend::PixelFormat::A8, "only RGB and RGBA formats are valid for a render texture");

    bool ret = false;
    do
    {
        _fullRect = _rtTextureRect = Rect(0, 0, w, h);
        w                          = (int)(w * CC_CONTENT_SCALE_FACTOR());
        h                          = (int)(h * CC_CONTENT_SCALE_FACTOR());
        _fullviewPort              = Rect(0, 0, w, h);

        // textures must be power of two squared
        int powW = 0;
        int powH = 0;

        if (backend::getGraphicsCapabilities().npot)
        {
            powW = w;
            powH = h;
        }
        else
        {
            powW = ccNextPOT(w);
            powH = ccNextPOT(h);
        }

        backend::TextureDescriptor descriptor;
        descriptor.width         = powW;
        descriptor.height        = powH;
        descriptor.textureUsage  = TextureUsage::RENDER_TARGET;
        descriptor.textureFormat = PixelFormat::RGBA8;
        _texture2D               = cc::IntrusivePtr{new Texture2D()}.detach();
        _texture2D->updateTextureDescriptor(descriptor, !!CC_ENABLE_PREMULTIPLIED_ALPHA);
        _renderTargetFlags = RenderTargetFlag::COLOR;

        if (PixelFormat::D24S8 == depthStencilFormat || sharedRenderTarget)
        {
            _renderTargetFlags       = RenderTargetFlag::COLOR | RenderTargetFlag::DEPTH_AND_STENCIL;
            descriptor.textureFormat = PixelFormat::D24S8;

            _depthStencilTexture = cc::IntrusivePtr{new Texture2D()}.detach();
            _depthStencilTexture->updateTextureDescriptor(descriptor);
        }

        CC_SAFE_RELEASE(_renderTarget);

        if (sharedRenderTarget)
        {
            _renderTarget = _director->getRenderer()->getOffscreenRenderTarget();
            _renderTarget->retain();
        }
        else
        {
             _renderTarget = backend::Device::getInstance()->newRenderTarget(
                 _renderTargetFlags, _texture2D ? _texture2D->getBackendTexture() : nullptr,
                 _depthStencilTexture ? _depthStencilTexture->getBackendTexture() : nullptr,
                 _depthStencilTexture ? _depthStencilTexture->getBackendTexture() : nullptr);	        
        }

        _renderTarget->setColorAttachment(_texture2D ? _texture2D->getBackendTexture() : nullptr);

        auto depthStencilTexture = _depthStencilTexture ? _depthStencilTexture->getBackendTexture() : nullptr;
        _renderTarget->setDepthAttachment(depthStencilTexture);
        _renderTarget->setStencilAttachment(depthStencilTexture);

        clearColorAttachment();

        _texture2D->setAntiAliasTexParameters();

        // retained
        setSprite(Sprite::createWithTexture(_texture2D).get());

        const auto api = cc::gfx::Device::getInstance()->getGfxAPI();
        if (api != cc::gfx::API::VULKAN && api != cc::gfx::API::METAL)
            _sprite->setFlippedY(true);

        if (_texture2D->hasPremultipliedAlpha())
        {
            _sprite->setBlendFunc(BlendFunc::ALPHA_PREMULTIPLIED);
            _sprite->setOpacityModifyRGB(true);
        }
        else
        {
            _sprite->setBlendFunc(BlendFunc::ALPHA_NON_PREMULTIPLIED);
            _sprite->setOpacityModifyRGB(false);
        }

        _texture2D->release();

        // Disabled by default.
        _autoDraw = false;

        // add sprite for backward compatibility
        addChild(_sprite);

        ret = true;
    } while (0);

    return ret;
}

void RenderTexture::setSprite(Sprite* sprite)
{
#if CC_ENABLE_GC_FOR_NATIVE_OBJECTS
    auto sEngine = ScriptEngineManager::getInstance()->getScriptEngine();
    if (sEngine)
    {
        if (sprite)
            sEngine->retainScriptObject(this, sprite);
        if (_sprite)
            sEngine->releaseScriptObject(this, _sprite);
    }
#endif  // CC_ENABLE_GC_FOR_NATIVE_OBJECTS
    CC_SAFE_RETAIN(sprite);
    CC_SAFE_RELEASE(_sprite);
    _sprite = sprite;
}

void RenderTexture::setVirtualViewport(const Vec2& rtBegin, const Rect& fullRect, const Rect& fullViewport)
{
    _rtTextureRect.origin.x = rtBegin.x;
    _rtTextureRect.origin.y = rtBegin.y;

    _fullRect = fullRect;

    _fullviewPort = fullViewport;
}

bool RenderTexture::isSharedRenderTarget() const
{
    return _renderTarget == _director->getRenderer()->getOffscreenRenderTarget();
}

void RenderTexture::beginWithClear(float r, float g, float b, float a)
{
    beginWithClear(r, g, b, a, 0, 0, ClearFlag::COLOR);
}

void RenderTexture::beginWithClear(float r, float g, float b, float a, float depthValue)
{
    beginWithClear(r, g, b, a, depthValue, 0, ClearFlag::COLOR | ClearFlag::DEPTH);
}

void RenderTexture::beginWithClear(float r, float g, float b, float a, float depthValue, int stencilValue)
{
    beginWithClear(r, g, b, a, depthValue, stencilValue, ClearFlag::ALL);
}

void RenderTexture::beginWithClear(float r,
                                   float g,
                                   float b,
                                   float a,
                                   float depthValue,
                                   int stencilValue,
                                   ClearFlag flags)
{
    setClearColor(Color4F(r, g, b, a));
    setClearDepth(depthValue);
    setClearStencil(stencilValue);
    setClearFlags(flags);
    begin();
    _director->getRenderer()->clear(_clearFlags, _clearColor, _clearDepth, _clearStencil, _globalZOrder);
}

void RenderTexture::clear(float r, float g, float b, float a)
{
    this->beginWithClear(r, g, b, a);
    this->end();
}

void RenderTexture::clearDepth(float depthValue)
{
    setClearDepth(depthValue);
}

void RenderTexture::clearStencil(int stencilValue)
{
    setClearStencil(stencilValue);
}

void RenderTexture::visit(Renderer* renderer, const Mat4& parentTransform, uint32_t parentFlags)
{
    // override visit.
    // Don't call visit on its children
    if (!_visible)
    {
        return;
    }

    uint32_t flags = processParentFlags(parentTransform, parentFlags);

    // IMPORTANT:
    // To ease the migration to v3.0, we still support the Mat4 stack,
    // but it is deprecated and your code should not rely on it
    _director->pushMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW);
    _director->loadMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW, _modelViewTransform);

    _sprite->visit(renderer, _modelViewTransform, flags);
    if (isVisitableByVisitingCamera())
    {
        draw(renderer, _modelViewTransform, flags);
    }

    _director->popMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW);

    // FIX ME: Why need to set _orderOfArrival to 0??
    // Please refer to https://github.com/cocos2d/cocos2d-x/pull/6920
    // setOrderOfArrival(0);
}

bool RenderTexture::saveToFileAsNonPMA(std::string_view filename, bool isRGBA, SaveFileCallbackType callback)
{
    std::string basename(filename);
    std::transform(basename.begin(), basename.end(), basename.begin(), ::tolower);

    if (basename.find(".png") != std::string::npos)
    {
        return saveToFileAsNonPMA(filename, Image::Format::PNG, isRGBA, callback);
    }
    else if (basename.find(".jpg") != std::string::npos)
    {
        if (isRGBA)
            CCLOG("RGBA is not supported for JPG format.");
        return saveToFileAsNonPMA(filename, Image::Format::JPG, false, callback);
    }
    else
    {
        CCLOG("Only PNG and JPG format are supported now!");
    }

    return saveToFileAsNonPMA(filename, Image::Format::JPG, false, callback);
}

bool RenderTexture::saveToFile(std::string_view filename, bool isRGBA, SaveFileCallbackType callback)
{
    std::string basename(filename);
    std::transform(basename.begin(), basename.end(), basename.begin(), ::tolower);

    if (basename.find(".png") != std::string::npos)
    {
        return saveToFile(filename, Image::Format::PNG, isRGBA, callback);
    }
    else if (basename.find(".jpg") != std::string::npos)
    {
        if (isRGBA)
            CCLOG("RGBA is not supported for JPG format.");
        return saveToFile(filename, Image::Format::JPG, false, callback);
    }
    else
    {
        CCLOG("Only PNG and JPG format are supported now!");
    }

    return saveToFile(filename, Image::Format::JPG, false, callback);
}

bool RenderTexture::saveToFileAsNonPMA(std::string_view fileName, Image::Format format, bool isRGBA,
                                       SaveFileCallbackType callback)
{
    return queueFileSave(fileName, format, isRGBA, true, std::move(callback));
}

bool RenderTexture::saveToFile(std::string_view fileName, Image::Format format, bool isRGBA,
                               SaveFileCallbackType callback)
{
    return queueFileSave(fileName, format, isRGBA, false, std::move(callback));
}

bool RenderTexture::queueFileSave(std::string_view fileName, Image::Format format, bool isRGBA, bool nonPMA,
                                  SaveFileCallbackType callback)
{
    CCASSERT(format == Image::Format::JPG || format == Image::Format::PNG,
             "the image can only be saved as JPG or PNG format");
    if (isRGBA && format == Image::Format::JPG)
        CCLOG("RGBA is not supported for JPG format");

    auto* renderer = _director->getRenderer();
    const auto writablePath = FileUtils::getInstance()->getWritablePath();
    if (renderer->isRendering() || !detail::ensureNativeDirectory(writablePath))
        return false;

    // Preserve the legacy read and callback timing. Each command owns its own callback.
    renderer->addOwnedCallbackCommand(
        [this, path = writablePath + std::string(fileName), isRGBA, nonPMA, callback = std::move(callback)] {
            newImage([&](IntrusivePtr<Image> image) {
                if (image)
                {
                    if (nonPMA && image->hasPremultipliedAlpha())
                        image->reversePremultipliedAlpha();
                    image->saveToFile(path, !isRGBA);
                }
                if (callback)
                    callback(this, path);
            });
        },
        std::make_shared<IntrusivePtr<RenderTexture>>(this), _globalZOrder);
    return true;
}

#if defined(CC_USE_VULKAN) || defined(CC_USE_METAL) || defined(CC_USE_GLES3)
namespace
{
bool supportsAsyncFileSave(gfx::API api)
{
#ifdef CC_USE_VULKAN
    if (api == gfx::API::VULKAN)
        return true;
#endif
#ifdef CC_USE_METAL
    if (api == gfx::API::METAL)
        return true;
#endif
#ifdef CC_USE_GLES3
    if (api == gfx::API::GLES3)
    {
        auto* gl = gfx::GLES3Device::getInstance();
        return gl && !gl->captureContextLost();
    }
#endif
    return false;
}

enum class SaveResult { PENDING, SAVED, FAILED };

struct SaveFile
{
    std::string path;
    bool rgba{};
    bool nonPMA{};
    bool premultiplied{};
    // Node captures deliver pixels to the main thread instead of encoding a file.
    std::unique_ptr<Image> image;
    std::atomic<SaveResult> result{SaveResult::PENDING};
};

// Only file data crosses to the device and writer. A dropped command, rejected
// submission or exception releases the last delivery without a successful write.
struct SaveDelivery
{
    explicit SaveDelivery(std::shared_ptr<SaveFile> output) : file(std::move(output)) {}
    ~SaveDelivery()
    {
        auto pending = SaveResult::PENDING;
        file->result.compare_exchange_strong(pending, SaveResult::FAILED);
    }

    void encode(const uint8_t* data, uint32_t w, uint32_t h, const std::atomic_bool* lost = nullptr)
    {
        Image encoded;
        Image& image = file->image ? *file->image : encoded;
        bool ok = (!lost || !lost->load()) && image.initWithRawData(data, size_t(w) * h * 4, w, h, 8, file->premultiplied);
        if (ok && file->nonPMA && image.hasPremultipliedAlpha())
            image.reversePremultipliedAlpha();
        if (ok && !file->image)
            ok = (!lost || !lost->load()) && image.saveToFile(file->path, !file->rgba);
        file->result.store(ok ? SaveResult::SAVED : SaveResult::FAILED);
    }

    std::shared_ptr<SaveFile> file;
};

struct SaveRequest
{
    IntrusivePtr<RenderTexture> target;
    IntrusivePtr<backend::TextureBackend> attachment;
    std::shared_ptr<SaveFile> file;
    RenderTexture::AsyncSaveFileCallback callback;
};

std::list<SaveRequest> pendingSaves; // Accessed only on the main thread.

void recordFileSave(gfx::Texture* source, const std::shared_ptr<SaveDelivery>& delivery)
{
    try
    {
        auto* commands = gfx::Device::getInstance()->getCommandBuffer();
        commands->customCommand([source, delivery](void* native) {
            try
            {
#ifdef CC_USE_VULKAN
                if (auto* vk = gfx::CCVKDevice::getInstance())
                {
                    vk->recordTargetCapture(native, source,
                        [delivery](const uint8_t* bytes, uint32_t w, uint32_t h, bool, const std::atomic_bool& lost) {
                            delivery->encode(bytes, w, h, &lost);
                        });
                    return;
                }
#endif
#ifdef CC_USE_GLES3
                if (auto* gl = gfx::GLES3Device::getInstance())
                {
                    gl->recordTargetCapture(native, source,
                        [delivery](uint8_t* bytes, uint32_t w, uint32_t h, const std::atomic_bool& lost) {
                            backend::flipPixelRows(bytes, size_t(w) * 4, h);
                            delivery->encode(bytes, w, h, &lost);
                        });
                    return;
                }
#endif
#ifdef CC_USE_METAL
                if (auto* metal = gfx::CCMTLDevice::getInstance())
                    metal->recordTargetCapture(native, source, [delivery](const uint8_t* bytes, uint32_t w, uint32_t h) {
                        delivery->encode(bytes, w, h);
                    });
#endif
            }
            catch (...)
            {
                CC_LOG_ERROR("Offscreen save: recording failed");
            }
        });
    }
    catch (...)
    {
        CC_LOG_ERROR("Offscreen save: could not enqueue copy");
    }
}

bool queueTargetCapture(RenderTexture* target, std::shared_ptr<SaveFile> file,
                        RenderTexture::AsyncSaveFileCallback callback)
{
    auto* renderer = Director::getInstance()->getRenderer();
    auto* renderTarget = target->getRenderTarget();
    auto* texture = target->getSprite() ? target->getSprite()->getTexture() : nullptr;
    auto* attachment = texture ? texture->getBackendTexture() : nullptr;
    if (!renderTarget || !attachment || attachment->getTextureFormat() != backend::PixelFormat::RGBA8 ||
        renderTarget->_color[0].texture != attachment || renderTarget->_color[0].level != 0)
        return false;
    auto* source = backend::UtilsGFX::getTexture(attachment);
    if (!source || !gfx::hasAllFlags(source->getInfo().usage, gfx::TextureUsageBit::TRANSFER_SRC))
        return false;

    file->premultiplied = texture->hasPremultipliedAlpha();
    auto delivery = std::make_shared<SaveDelivery>(file);
    pendingSaves.push_back({target, attachment, file, std::move(callback)});
    try
    {
        renderer->addOwnedCallbackCommand([source, delivery] { recordFileSave(source, delivery); },
            std::make_shared<IntrusivePtr<backend::TextureBackend>>(attachment), target->getGlobalZOrder());
    }
    catch (...)
    {
        pendingSaves.pop_back();
        throw;
    }
    return true;
}
} // namespace
#endif

bool detail::queueNodeCapture(RenderTexture* target, std::function<void(IntrusivePtr<Image>)> callback)
{
#if defined(CC_USE_VULKAN) || defined(CC_USE_METAL) || defined(CC_USE_GLES3)
    auto* device = gfx::Device::getInstance();
    if (!device || !supportsAsyncFileSave(device->getGfxAPI()))
        return false;
    try
    {
        auto file = std::make_shared<SaveFile>();
        file->image = std::make_unique<Image>();
        return queueTargetCapture(target, file,
            [file, callback = std::move(callback)](RenderTexture*, std::string_view, bool ok) {
                IntrusivePtr<Image> image;
                if (ok)
                    image = file->image.release();
                callback(std::move(image));
            });
    }
    catch (...)
    {
        CC_LOG_ERROR("Could not queue node capture");
    }
#endif
    return false;
}

void RenderTexture::processFileSaves(bool closing)
{
#if defined(CC_USE_VULKAN) || defined(CC_USE_METAL) || defined(CC_USE_GLES3)
    if (closing)
    {
        // Submit the last frame's device commands before draining their writers.
        if (auto* device = gfx::Device::getInstance(); device && !pendingSaves.empty())
        {
#ifdef CC_USE_METAL
            if (auto* metal = gfx::CCMTLDevice::getInstance())
            {
                device->pollGpuCompletions(true);
                metal->drainTargetCaptures();
            }
#endif
#ifdef CC_USE_GLES3
            if (device->getGfxAPI() == gfx::API::GLES3)
                device->pollGpuCompletions(true);
#endif
        }
        // Never call Lua during teardown.
        pendingSaves.clear();
        return;
    }

    if (pendingSaves.empty())
        return;

    // Detach the completed prefix before invoking callbacks. A callback can
    // submit another save, including one for the same texture and filename.
    std::list<SaveRequest> ready;
    while (!pendingSaves.empty() && pendingSaves.front().file->result.load() != SaveResult::PENDING)
        ready.splice(ready.end(), pendingSaves, pendingSaves.begin());
    for (auto& request : ready)
    {
        const bool saved = request.file->result.load() == SaveResult::SAVED;
        if (!saved && !request.file->path.empty())
            CC_LOG_ERROR("Offscreen save failed: %s", request.file->path.c_str());
        if (request.callback)
        {
            try
            {
                request.callback(request.target.get(), request.file->path, saved);
            }
            catch (...)
            {
                CC_LOG_ERROR("Offscreen save callback threw");
            }
        }
    }
#endif
}

bool RenderTexture::saveToFileAsync(std::string_view name, bool isRGBA, AsyncSaveFileCallback callback)
{
    return queueAsyncFileSave(name, isRGBA, false, std::move(callback));
}

bool RenderTexture::saveToFileAsNonPMAAsync(std::string_view name, bool isRGBA, AsyncSaveFileCallback callback)
{
    return queueAsyncFileSave(name, isRGBA, true, std::move(callback));
}

bool RenderTexture::queueAsyncFileSave(std::string_view name, bool isRGBA, bool nonPMA, AsyncSaveFileCallback callback)
{
#if defined(CC_USE_VULKAN) || defined(CC_USE_METAL) || defined(CC_USE_GLES3)
    auto* device = gfx::Device::getInstance();
    auto* renderer = _director->getRenderer();
    if (!device || !supportsAsyncFileSave(device->getGfxAPI()) || !renderer || renderer->isRendering() ||
        name.empty() || name.find('\0') != std::string_view::npos)
        return false;

    try
    {
        auto* fs = FileUtils::getInstance();
        const auto ext = fs->getFileExtension(name);
        if (ext != ".png" && ext != ".jpg")
            return false;
        const auto writablePath = fs->getWritablePath();
        if (!detail::ensureNativeDirectory(writablePath))
            return false;

        auto file = std::make_shared<SaveFile>();
        file->path = writablePath + std::string(name);
        file->rgba = isRGBA && ext == ".png";
        file->nonPMA = nonPMA;
        return queueTargetCapture(this, std::move(file), std::move(callback));
    }
    catch (...)
    {
        CC_LOG_ERROR("Offscreen save: could not accept request");
    }
#endif
    return false;
}

/* get buffer as Image */
void RenderTexture::newImage(std::function<void(cc::IntrusivePtr<Image>)> imageCallback, bool flipImage)
{
    if (!imageCallback)
        return;
    if (!_texture2D || _pixelFormat != backend::PixelFormat::RGBA8)
    {
        imageCallback(nullptr);
        return;
    }

    const bool hasPremultipliedAlpha = _texture2D->hasPremultipliedAlpha();
    _director->getRenderer()->readPixels(_renderTarget, [=](const backend::PixelBufferDescriptor& pbd) {
        cc::IntrusivePtr<Image> image;
        if (pbd)
        {
            image = utils::makeInstance<Image>(&Image::initWithRawData, pbd._data.getBytes(), pbd._data.getSize(),
                                               pbd._width, pbd._height, 8, hasPremultipliedAlpha);
            if (image && flipImage)
                backend::flipPixelRows(image->getData(), pbd._width * 4, pbd._height);
        }
        imageCallback(std::move(image));
    });
}

void RenderTexture::draw(Renderer* renderer, const Mat4& transform, uint32_t flags)
{
    if (_autoDraw)
    {
        // Begin will create a render group using new render target
        begin();

        // clear screen
        _director->getRenderer()->clear(_clearFlags, _clearColor, _clearDepth, _clearStencil, _globalZOrder);

        //! make sure all children are drawn
        sortAllChildren();

        for (const auto& child : _children)
        {
            if (child != _sprite)
                child->visit(renderer, transform, flags);
        }

        // End will pop the current render group
        end();
    }
}

static void setTargetProjection(Director* director, const Vec2& targetSize)
{
    director->setProjection(director->getProjection());
    const Vec2 window = director->getWinSizeInPixels();
    // The projection already contains the backend's clip-space conversion.
    // Resizing the viewport only scales scene coordinates in X and Y.
    Mat4 scale;
    Mat4::createScale(window.width / targetSize.width, window.height / targetSize.height, 1.0f, &scale);
    director->multiplyMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION, scale);
}

void RenderTexture::onBegin()
{
    _oldProjMatrix = _director->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);
    _director->loadMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION, _projectionMatrix);

    _oldTransMatrix = _director->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW);
    _director->loadMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW, _transformMatrix);

    if (!_keepMatrix)
        setTargetProjection(_director, _texture2D->getContentSizeInPixels());

    Rect viewport;
    viewport.size.width           = _fullviewPort.size.width;
    viewport.size.height          = _fullviewPort.size.height;
    float viewPortRectWidthRatio  = float(viewport.size.width) / _fullRect.size.width;
    float viewPortRectHeightRatio = float(viewport.size.height) / _fullRect.size.height;
    viewport.origin.x             = (_fullRect.origin.x - _rtTextureRect.origin.x) * viewPortRectWidthRatio;
    viewport.origin.y             = (_fullRect.origin.y - _rtTextureRect.origin.y) * viewPortRectHeightRatio;

    Renderer* renderer = _director->getRenderer();

    _oldViewport = renderer->getViewport();
    renderer->setViewPort(viewport.origin.x, viewport.origin.y, viewport.size.width, viewport.size.height);

    _oldRenderTarget = renderer->getRenderTarget();
    renderer->setRenderTarget(_renderTarget);
}

void RenderTexture::onEnd()
{
    _director->loadMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION, _oldProjMatrix);
    _director->loadMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW, _oldTransMatrix);

    Renderer* renderer = _director->getRenderer();
    renderer->setViewPort(_oldViewport.x, _oldViewport.y, _oldViewport.w, _oldViewport.h);

    renderer->setRenderTarget(_oldRenderTarget);
}

void RenderTexture::begin()
{
    _director->pushMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);
    _projectionMatrix = _director->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);

    _director->pushMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW);
    _transformMatrix = _director->getMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW);

    if (!_keepMatrix)
        setTargetProjection(_director, _texture2D->getContentSizeInPixels());


    Renderer* renderer = _director->getRenderer();
    auto* groupCommand = renderer->getNextGroupCommand();
    groupCommand->init(_globalZOrder);
    renderer->addCommand(groupCommand);
    renderer->pushGroup(groupCommand->getRenderQueueID());

    auto beginCommand = renderer->nextCallbackCommand();
    beginCommand->init(_globalZOrder);
    beginCommand->func = CC_CALLBACK_0(RenderTexture::onBegin, this);
    renderer->addCommand(beginCommand);
}

void RenderTexture::end()
{
    Renderer* renderer = _director->getRenderer();

    auto endCommand = renderer->nextCallbackCommand();
    endCommand->init(_globalZOrder);
    endCommand->func = CC_CALLBACK_0(RenderTexture::onEnd, this);

    renderer->addCommand(endCommand);
    renderer->popGroup();

    _director->popMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_PROJECTION);
    _director->popMatrix(MATRIX_STACK_TYPE::MATRIX_STACK_MODELVIEW);
}

void RenderTexture::setClearFlags(ClearFlag clearFlags)
{
    _clearFlags = clearFlags;
    if (_clearFlags != ClearFlag::NONE && !_depthStencilTexture)
    {
        _clearFlags = ClearFlag::COLOR;
    }
}

void RenderTexture::clearColorAttachment()
{
    // Construction may be followed by a resize or destruction before this queue runs.
    // Keep just the attachment alive and pair the switches within this clear.
    struct ClearTarget
    {
        cc::IntrusivePtr<backend::RenderTarget> target;
        backend::RenderTarget* previous = nullptr;
    };
    auto pass = std::make_shared<ClearTarget>();
    pass->target = _renderTarget;
    auto* renderer = _director->getRenderer();
    renderer->addOwnedCallbackCommand([renderer, state = pass.get()] {
        state->previous = renderer->getRenderTarget();
        renderer->setRenderTarget(state->target);
    }, pass, _globalZOrder);
    renderer->clearOwned(ClearFlag::COLOR, Color4F(0.f, 0.f, 0.f, 0.f), 1, 0, _globalZOrder, pass);
    renderer->addOwnedCallbackCommand([renderer, state = pass.get()] {
        renderer->setRenderTarget(state->previous);
    }, pass, _globalZOrder);
}

NS_CC_END
