/****************************************************************************
 Copyright (c) 2010-2012 cocos2d-x.org
 Copyright (c) 2013-2016 Chukong Technologies Inc.
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.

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
#import <UIKit/UIKit.h>

#include "platform/ios/CCRenderView-ios.h"
#include "platform/ios/DirectorCaller-ios.h"
#include "platform/ios/RenderViewImpl-ios.h"
#include "platform/ios/TextInput-ios.h"
#include "platform/TextInputBackend.h"
#include "base/Touch.h"
#include "base/Director.h"
#include "base/EventDispatcher.h"
#include "base/Configuration.h"
#include "renderer/backend/gfx/DeviceGFX.h"

#include "gfx-base/GFXDef-common.h"
#include "GFXDeviceManager.h"

NS_CC_BEGIN

void* RenderViewImpl::_pixelFormat      = kEAGLColorFormatRGB565;
int RenderViewImpl::_depthFormat        = GL_DEPTH_COMPONENT16;
int RenderViewImpl::_multisamplingCount = 0;

cc::IntrusivePtr<RenderViewImpl> RenderViewImpl::createWithNativeView(void* nativeView)
{
    cc::IntrusivePtr ret{new RenderViewImpl};
    if (ret->initWithNativeView(nativeView))
    {
        return ret;
    }
    return nullptr;
}

cc::IntrusivePtr<RenderViewImpl> RenderViewImpl::create(std::string_view viewName)
{
    cc::IntrusivePtr ret{new RenderViewImpl};
    if (ret->initWithFullScreen(viewName))
    {
        return ret;
    }
    return nullptr;
}

cc::IntrusivePtr<RenderViewImpl> RenderViewImpl::createWithRect(std::string_view viewName, const Rect& rect, float frameZoomFactor)
{
    cc::IntrusivePtr ret{new RenderViewImpl};
    if (ret->initWithRect(viewName, rect, frameZoomFactor))
    {
        return ret;
    }
    return nullptr;
}

cc::IntrusivePtr<RenderViewImpl> RenderViewImpl::createWithFullScreen(std::string_view viewName)
{
    cc::IntrusivePtr ret{new RenderViewImpl()};
    if (ret->initWithFullScreen(viewName))
    {
        return ret;
    }
    return nullptr;
}

void RenderViewImpl::convertAttrs()
{
    if (_renderViewAttributes.redBits == 8 && _renderViewAttributes.greenBits == 8 && _renderViewAttributes.blueBits == 8 &&
        _renderViewAttributes.alphaBits == 8)
    {
        _pixelFormat = kEAGLColorFormatRGBA8;
    }
    else if (_renderViewAttributes.redBits == 5 && _renderViewAttributes.greenBits == 6 && _renderViewAttributes.blueBits == 5 &&
             _renderViewAttributes.alphaBits == 0)
    {
        _pixelFormat = kEAGLColorFormatRGB565;
    }
    else
    {
        CCASSERT(0, "Unsupported render buffer pixel format. Using default");
    }

    if (_renderViewAttributes.depthBits == 24 && _renderViewAttributes.stencilBits == 8)
    {
        _depthFormat = GL_DEPTH24_STENCIL8_OES;
    }
    else if (_renderViewAttributes.depthBits == 0 && _renderViewAttributes.stencilBits == 0)
    {
        _depthFormat = 0;
    }
    else
    {
        CCASSERT(0, "Unsupported format for depth and stencil buffers. Using default");
    }

    _multisamplingCount = _renderViewAttributes.multisamplingCount;
}

RenderViewImpl::RenderViewImpl() {}

RenderViewImpl::~RenderViewImpl()
{
    detachTextInput();
    // Safeguard for destruction without end(): release the gfx swapchains while the
    // gfx device still exists, before the native view's CAMetalLayer goes away.
    backend::DeviceGFX::shutdownSurface();
    // CCRenderView *renderView = (CCRenderView*) _nativeView;
    //[renderView release];
}

bool RenderViewImpl::initWithNativeView(void* nativeView)
{
    CCRenderView* renderView = (CCRenderView*)nativeView;

    if (!setupGfxSurface(nativeView))
        return false;

    _nativeView = nativeView;

    _screenSize.width = _designResolutionSize.width = [renderView getWidth];
    _screenSize.height = _designResolutionSize.height = [renderView getHeight];
    attachTextInput();
    //    _scaleX = _scaleY = [renderView contentScaleFactor];

    return true;
}

bool RenderViewImpl::setupGfxSurface(void* nativeView)
{
    auto renderView = (CCRenderView*)nativeView;
    if (!renderView)
        return false;

    // The renderer's DeviceGFX singleton asserts unless a gfx device already exists;
    // create it here, before Director::setRenderView runs Renderer::init.
    if (!cc::gfx::Device::getInstance())
    {
        const auto& cfgMT = Configuration::getInstance()->getValue("GFXMultithreaded");
        cc::gfx::DeviceManager::DETACH_DEVICE_THREAD =
            cfgMT.getType() != Value::Type::BOOLEAN || cfgMT.asBool();

        cc::gfx::DeviceInfo info;
        const auto device = cc::gfx::DeviceManager::create(info, cc::gfx::API::METAL);
        if (!device)
        {
            CC_LOG_ERROR("iOS RenderViewImpl: failed to create a gfx Metal device");
            return false;
        }
        if (device->getGfxAPI() != cc::gfx::API::METAL)
        {
            CC_LOG_ERROR("iOS RenderViewImpl: Metal device creation fell back to unsupported API %d",
                static_cast<int>(device->getGfxAPI()));
            // No renderer adapter or swapchain exists yet; destroy the rejected gfx device first.
            device->destroy();
            delete device;
            return false;
        }
    }

    const auto width  = (uint32_t)[renderView getWidth];
    const auto height = (uint32_t)[renderView getHeight];
    if (!width || !height)
    {
        CC_LOG_ERROR("iOS RenderViewImpl: invalid surface size %ux%u", width, height);
        return false;
    }

    // gfx Metal on iOS adopts the CAMetalLayer of the given UIView when the renderer
    // creates the swapchain; the default attachments stay owned by the gfx swapchain.
    backend::DeviceGFX::setSwapchainInfo(nativeView, _renderViewAttributes.vsync, width, height);
    CC_LOG_INFO("iOS Metal surface: view %p, framebuffer %ux%u, VSync %s", nativeView, width, height,
        _renderViewAttributes.vsync ? "on" : "off");
    return true;
}

bool RenderViewImpl::initWithRect(std::string_view viewName, const Rect& rect, float frameZoomFactor)
{
    CGRect r = CGRectMake(rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
    convertAttrs();
    CCRenderView* nativeView = [CCRenderView viewWithFrame:r
                                         pixelFormat:(NSString*)_pixelFormat
                                         depthFormat:_depthFormat
                                  preserveBackbuffer:NO
                                          sharegroup:nil
                                       multiSampling:NO
                                     numberOfSamples:0];

    // Not available on tvOS
#if !defined(CC_TARGET_OS_TVOS)
    [nativeView setMultipleTouchEnabled:YES];
#endif

    if (!setupGfxSurface(nativeView))
        return false;

    _screenSize.width = _designResolutionSize.width = [nativeView getWidth];
    _screenSize.height = _designResolutionSize.height = [nativeView getHeight];
    //    _scaleX = _scaleY = [nativeView contentScaleFactor];

    _nativeView = nativeView;
    attachTextInput();

    return true;
}

bool RenderViewImpl::initWithFullScreen(std::string_view viewName)
{
    CGRect rect = [[UIScreen mainScreen] bounds];
    Rect r;
    r.origin.x    = rect.origin.x;
    r.origin.y    = rect.origin.y;
    r.size.width  = rect.size.width;
    r.size.height = rect.size.height;

    return initWithRect(viewName, r, 1);
}

bool RenderViewImpl::isRenderReady()
{
    return _nativeView != nullptr;
}

bool RenderViewImpl::setContentScaleFactor(float contentScaleFactor)
{
    CC_ASSERT(_resolutionPolicy == ResolutionPolicy::UNKNOWN);  // cannot enable retina mode
    _scaleX = _scaleY = contentScaleFactor;

    CCRenderView* nativeView = (CCRenderView*)_nativeView;
    [nativeView setNeedsLayout];

    return true;
}

float RenderViewImpl::getContentScaleFactor() const
{
    CCRenderView* nativeView = (CCRenderView*)_nativeView;

    float scaleFactor = [nativeView contentScaleFactor];

    //    CCASSERT(scaleFactor == _scaleX == _scaleY, "Logic error in RenderView::getContentScaleFactor");

    return scaleFactor;
}

void RenderViewImpl::end()
{
    [CCDirectorCaller destroy];
    detachTextInput();

    // Release the gfx swapchains while the device queue is alive and before the native
    // view goes away; the gfx device itself is destroyed by Director teardown.
    backend::DeviceGFX::shutdownSurface();

    // destroy CCRenderView
    CCRenderView* nativeView = (CCRenderView*)_nativeView;

    [nativeView removeFromSuperview];
    //[nativeView release];
    release();
}

void RenderViewImpl::swapBuffers()
{
    // gfx presents through its own swapchain; the Director per-frame call stays a no-op.
}

void RenderViewImpl::updateLayoutSize(float width, float height)
{
    if (_screenSize.width == width && _screenSize.height == height)
        return;

    setFrameSize(width, height);
    updateDesignResolutionSize();

    auto director = Director::getInstance();
    director->setViewport();
    // The gfx CommandBuffer listens for this event and resizes its swapchain at beginFrame.
    director->getEventDispatcher()->dispatchCustomEvent("renderview_window_resized", nullptr);
}

void RenderViewImpl::attachTextInput()
{
    auto backend = createIOSTextInputBackend(_nativeView);
    if (!backend)
        return;
    setTextInputWindow(getTextInputService().registerWindow(std::move(backend), true, [this](const TextInputArea& area) {
        auto windowArea = textInputAreaToWindow(area);
        auto host = (CCRenderView*)_nativeView;
        const auto frameSize = getFrameSize();
        if (!windowArea || frameSize.width <= 0 || frameSize.height <= 0 || CGRectIsEmpty(host.bounds))
            return std::optional<TextInputArea>{};
        const auto size = host.bounds.size;
        const auto toPoints = [&](TextInputRect& rect) {
            rect.x *= size.width / frameSize.width;
            rect.width *= size.width / frameSize.width;
            rect.y *= size.height / frameSize.height;
            rect.height *= size.height / frameSize.height;
        };
        toPoints(windowArea->caret);
        toPoints(windowArea->line);
        if (windowArea->clip)
            toPoints(*windowArea->clip);
        return windowArea;
    }));
}

void RenderViewImpl::detachTextInput()
{
    const auto id = getTextInputWindow();
    if (!id)
        return;
    setTextInputWindow(0);
    getTextInputService().unregisterWindow(id);
}

Rect RenderViewImpl::getSafeAreaRect() const
{
    CCRenderView* nativeView = (CCRenderView*)_nativeView;

#if __IPHONE_OS_VERSION_MAX_ALLOWED >= 110000
    float version = [[UIDevice currentDevice].systemVersion floatValue];
    if (version >= 11.0f)
    {
    #pragma clang diagnostic push
    #pragma clang diagnostic ignored "-Wpartial-availability"
        UIEdgeInsets safeAreaInsets = nativeView.safeAreaInsets;
    #pragma clang diagnostic pop

        // Multiply contentScaleFactor since safeAreaInsets return points.
        safeAreaInsets.left *= nativeView.contentScaleFactor;
        safeAreaInsets.right *= nativeView.contentScaleFactor;
        safeAreaInsets.top *= nativeView.contentScaleFactor;
        safeAreaInsets.bottom *= nativeView.contentScaleFactor;

        // Get leftBottom and rightTop point in UI coordinates
        Vec2 leftBottom = Vec2(safeAreaInsets.left, _screenSize.height - safeAreaInsets.bottom);
        Vec2 rightTop   = Vec2(_screenSize.width - safeAreaInsets.right, safeAreaInsets.top);

        // Convert a point from UI coordinates to which in design resolution coordinate.
        leftBottom.x = (leftBottom.x - _viewPortRect.origin.x) / _scaleX,
        leftBottom.y = (leftBottom.y - _viewPortRect.origin.y) / _scaleY;
        rightTop.x   = (rightTop.x - _viewPortRect.origin.x) / _scaleX,
        rightTop.y   = (rightTop.y - _viewPortRect.origin.y) / _scaleY;

        // Adjust points to make them inside design resolution
        leftBottom.x = MAX(leftBottom.x, 0);
        leftBottom.y = MIN(leftBottom.y, _designResolutionSize.height);
        rightTop.x   = MIN(rightTop.x, _designResolutionSize.width);
        rightTop.y   = MAX(rightTop.y, 0);

        // Convert to GL coordinates
        leftBottom = Director::getInstance()->convertToWorldSpace(leftBottom);
        rightTop   = Director::getInstance()->convertToWorldSpace(rightTop);

        return Rect(leftBottom.x, leftBottom.y, rightTop.x - leftBottom.x, rightTop.y - leftBottom.y);
    }
#endif

    // If running on iOS devices lower than 11.0, return visiable rect instead.
    return RenderView::getSafeAreaRect();
}

NS_CC_END
