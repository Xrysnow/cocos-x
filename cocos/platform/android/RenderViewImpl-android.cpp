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
#include "platform/android/RenderViewImpl-android.h"
#include "base/Director.h"
#include "base/Macros.h"
#include "platform/android/jni/JniHelper.h"
#include "platform/TextInputBackend.h"
#include "platform/TextInputService.h"
#include "GL.h"


#include "gfx-base/GFXDef-common.h"
#include "GFXDeviceManager.h"
#include "renderer/backend/gfx/DeviceGFX.h"

#include <algorithm>
#include <stdlib.h>
#include <android/log.h>

#define DEFAULT_MARGIN_ANDROID 30.0f
#define WIDE_SCREEN_ASPECT_RATIO_ANDROID 2.0f

void cocos_android_render_host_ended();
cc::Size cocos_android_render_host_size();

NS_CC_BEGIN

std::unique_ptr<TextInputBackend> createAndroidTextInputBackend();

cc::IntrusivePtr<RenderViewImpl> RenderViewImpl::createWithRect(std::string_view viewName, const Rect& rect, float frameZoomFactor, bool resizable)
{
    cc::IntrusivePtr ret{new RenderViewImpl};
    if (ret && ret->initWithRect(viewName, rect, frameZoomFactor, resizable))
    {
        return ret;
    }
    return nullptr;
}

cc::IntrusivePtr<RenderViewImpl> RenderViewImpl::create(std::string_view viewName)
{
    cc::IntrusivePtr ret{new RenderViewImpl};
    if (ret && ret->initWithFullScreen(viewName))
    {
        return ret;
    }
    return nullptr;
}

cc::IntrusivePtr<RenderViewImpl> RenderViewImpl::createWithFullScreen(std::string_view viewName)
{
    cc::IntrusivePtr ret{new RenderViewImpl()};
    if (ret && ret->initWithFullScreen(viewName))
    {
        return ret;
    }
    return nullptr;
}

RenderViewImpl::RenderViewImpl() = default;

RenderViewImpl::~RenderViewImpl()
{
    detachTextInputWindow();
}

void RenderViewImpl::attachTextInputWindow()
{
    if (getTextInputWindow())
        return;
    setTextInputWindow(getTextInputService().registerWindow(createAndroidTextInputBackend(), true,
        [this](const TextInputArea& area) {
            auto mapped = textInputAreaToWindow(area);
            if (!mapped || area.space != TextInputSpace::design)
                return mapped;
            const auto dpi = JniHelper::callStaticIntMethod("org/cocos/lib/CocosEngine", "getDPI");
            const auto toDp = dpi > 0 ? 160.0 / dpi : 1.0;
            const auto convert = [toDp](TextInputRect& rect) {
                rect.x *= toDp;
                rect.y *= toDp;
                rect.width *= toDp;
                rect.height *= toDp;
            };
            convert(mapped->caret);
            convert(mapped->line);
            if (mapped->clip)
                convert(*mapped->clip);
            return mapped;
        }));
}

void RenderViewImpl::detachTextInputWindow()
{
    if (getTextInputWindow())
    {
        getTextInputService().unregisterWindow(getTextInputWindow());
        setTextInputWindow(0);
    }
}

bool RenderViewImpl::initWithRect(std::string_view /*viewName*/, const Rect& /*rect*/, float /*frameZoomFactor*/, bool /*resizable*/)
{
    // RenderHost establishes the gfx device and native window before any view.
    return cc::gfx::Device::getInstance() != nullptr;
}

bool RenderViewImpl::initWithFullScreen(std::string_view viewName)
{
    return cc::gfx::Device::getInstance() != nullptr;
}

bool RenderViewImpl::isRenderReady()
{
    return (_screenSize.width != 0 && _screenSize.height != 0);
}

void RenderViewImpl::end()
{
    detachTextInputWindow();
    cocos_android_render_host_ended();
    JniHelper::callStaticVoidMethod("org.cocos.lib.CocosEngine", "onExit");
    release();
}

void RenderViewImpl::swapBuffers() {}

Size RenderViewImpl::getNativeSurfaceSize() const
{
    return cocos_android_render_host_size();
}

Rect RenderViewImpl::getSafeAreaRect() const
{
    Rect safeAreaRect       = RenderView::getSafeAreaRect();
    if (_screenSize.width <= 0 || _screenSize.height <= 0 || _scaleX <= 0 || _scaleY <= 0 ||
        safeAreaRect.size.width <= 0 || safeAreaRect.size.height <= 0)
        return safeAreaRect;

    float deviceAspectRatio = 0;
    if (safeAreaRect.size.height > safeAreaRect.size.width)
    {
        deviceAspectRatio = safeAreaRect.size.height / safeAreaRect.size.width;
    }
    else
    {
        deviceAspectRatio = safeAreaRect.size.width / safeAreaRect.size.height;
    }

    float marginX = DEFAULT_MARGIN_ANDROID / _scaleX;
    float marginY = DEFAULT_MARGIN_ANDROID / _scaleY;

    bool isScreenRound   = JniHelper::callStaticBooleanMethod("org/cocos/lib/CocosEngine", "isScreenRound");
    bool hasSoftKeys     = JniHelper::callStaticBooleanMethod("org/cocos/lib/CocosEngine", "hasSoftKeys");
    bool isCutoutEnabled = JniHelper::callStaticBooleanMethod("org/cocos/lib/CocosEngine", "isCutoutEnabled");

    float insetTop = 0.0f;
    float insetBottom = 0.0f;
    float insetLeft = 0.0f;
    float insetRight = 0.0f;

    const ccstd::pod_vector<int32_t> cornerRadii =
            JniHelper::callStaticIntArrayMethod("org/cocos/lib/CocosEngine", "getDeviceCornerRadii");

    if (isScreenRound)
    {
        // edge screen (ex. Samsung Galaxy s7, s9, s9+, Note 9, Nokia 8 Sirocco, Sony Xperia XZ3, Oppo Find X...)
        if (safeAreaRect.size.width < safeAreaRect.size.height)
        {
            safeAreaRect.origin.y += marginY * 2.f;
            safeAreaRect.size.height -= (marginY * 2.f);

            safeAreaRect.origin.x += marginX;
            safeAreaRect.size.width -= (marginX * 2.f);
        }
        else
        {
            safeAreaRect.origin.y += marginY;
            safeAreaRect.size.height -= (marginY * 2.f);

            // landscape: no changes with X-coords
        }
    }
    else if (deviceAspectRatio >= WIDE_SCREEN_ASPECT_RATIO_ANDROID || cornerRadii.size() >= 4)
    {
        // almost all devices on the market have round corners if
        // deviceAspectRatio more than 2 (@see "android.max_aspect" parameter in AndroidManifest.xml)

        // cornerRadii is only available in API31+ (Android 12+)
        if (cornerRadii.size() >= 4)
        {
            if (safeAreaRect.size.width < safeAreaRect.size.height)
            {
                if (hasSoftKeys)
                {
                    safeAreaRect.origin.y += marginY;
                    safeAreaRect.size.height -= (marginY * 2);
                }

                // portrait
                insetTop = isCutoutEnabled ? cornerRadii[3] : 0;
                insetBottom = isCutoutEnabled ? cornerRadii[0] : 0;
            }
            else
            {
                // landscape
                insetLeft = isCutoutEnabled ? cornerRadii[1] : 0;
                insetRight = isCutoutEnabled ? cornerRadii[2] : 0;
            }
        }
        else
        {
            float bottomMarginIfPortrait = 0;
            if (hasSoftKeys)
            {
                bottomMarginIfPortrait = marginY * 2.f;
            }

            if (safeAreaRect.size.width < safeAreaRect.size.height)
            {
                // portrait: double margin space if device has soft menu
                safeAreaRect.origin.y += bottomMarginIfPortrait;
                safeAreaRect.size.height -= (bottomMarginIfPortrait + marginY);
            }
            else
            {
                // landscape: ignore double margin at the bottom in any cases
                // prepare single margin for round corners
                safeAreaRect.origin.y += marginY;
                safeAreaRect.size.height -= (marginY * 2.f);
            }
        }
    }
    else
    {
        if (hasSoftKeys && (safeAreaRect.size.width < safeAreaRect.size.height))
        {
            // portrait: preserve only for soft system menu
            safeAreaRect.origin.y += marginY * 2.f;
            safeAreaRect.size.height -= (marginY * 2.f);
        }
    }

    // WindowInsets describe actual occlusion even when the window uses the default cutout mode.
    // Convert the unobscured surface bounds to design units before intersecting with the visible
    // rect. A letterbox or an existing margin may already cover some or all of an inset.
    const auto safeInsets = JniHelper::callStaticIntArrayMethod("org/cocos/lib/CocosEngine", "getSafeInsets");
    if (safeInsets.size() >= 4)
    {
        const float left   = (std::max<float>(safeInsets[1], insetLeft) - _viewPortRect.origin.x) / _scaleX;
        const float bottom = (std::max<float>(safeInsets[0], insetBottom) - _viewPortRect.origin.y) / _scaleY;
        const float right  = (_screenSize.width - std::max<float>(safeInsets[2], insetRight) - _viewPortRect.origin.x) / _scaleX;
        const float top    = (_screenSize.height - std::max<float>(safeInsets[3], insetTop) - _viewPortRect.origin.y) / _scaleY;

        const float x = std::max(safeAreaRect.getMinX(), left);
        const float y = std::max(safeAreaRect.getMinY(), bottom);
        const float w = std::max(0.f, std::min(safeAreaRect.getMaxX(), right) - x);
        const float h = std::max(0.f, std::min(safeAreaRect.getMaxY(), top) - y);
        safeAreaRect.setRect(x, y, w, h);
    }

    return safeAreaRect;
}

void RenderViewImpl::queueOperation(void (*op)(void*), void* param)
{
    JniHelper::callStaticVoidMethod("org.cocos.lib.CocosEngine", "queueOperation", (jlong)(uintptr_t)op,
                                    (jlong)(uintptr_t)param);
}

NS_CC_END
