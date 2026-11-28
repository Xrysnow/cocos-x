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
#pragma once

#include "base/Ref.h"
#include "platform/Common.h"
#include "platform/RenderView.h"

NS_CC_BEGIN

/** Render view backed by a native iOS view. */
class CC_DLL RenderViewImpl : public RenderView
{
public:
    /** Creates a render view backed by an Objective-C CCRenderView instance. */
    static cc::IntrusivePtr<RenderViewImpl> createWithNativeView(void* nativeView);
    static cc::IntrusivePtr<RenderViewImpl> createWithEAGLView(void* nativeView)
    {
        return createWithNativeView(nativeView);
    }

    /** creates a RenderViewImpl with a title name in fullscreen mode */
    static cc::IntrusivePtr<RenderViewImpl> create(std::string_view viewName);

    /** creates a RenderViewImpl with a title name, a rect and the zoom factor */
    static cc::IntrusivePtr<RenderViewImpl> createWithRect(std::string_view viewName, const Rect& rect, float frameZoomFactor = 1.0f);

    /** creates a RenderViewImpl with a name in fullscreen mode */
    static cc::IntrusivePtr<RenderViewImpl> createWithFullScreen(std::string_view viewName);

    static void convertAttrs();
    static void* _pixelFormat;
    static int _depthFormat;
    static int _multisamplingCount;

    /** sets the content scale factor */
    virtual bool setContentScaleFactor(float contentScaleFactor) override;

    /** returns the content scale factor */
    virtual float getContentScaleFactor() const override;

    /** returns whether or not the view is in Retina Display mode */
    virtual bool isRetinaDisplay() const override { return getContentScaleFactor() == 2.0; }

    /** returns the objective-c CCRenderView instance */
    std::optional<DisplayInfo> getCurrentDisplayInfo() const override;
    virtual void* getNativeView() const override { return _nativeView; }

    // overrides
    virtual bool isRenderReady() override;
    virtual void end() override;
    virtual void swapBuffers() override;

    virtual Rect getSafeAreaRect() const override;

    /** Applies a CCRenderView layout change (size in real pixels) to the frame size, design
     *  resolution and the gfx renderer, which resizes its swapchain at the next beginFrame.
     */
    void updateLayoutSize(float width, float height);

protected:
    RenderViewImpl();
    virtual ~RenderViewImpl();

    bool initWithNativeView(void* nativeView);
    bool initWithEAGLView(void* nativeView) { return initWithNativeView(nativeView); }
    bool initWithRect(std::string_view viewName, const Rect& rect, float frameZoomFactor);
    bool initWithFullScreen(std::string_view viewName);

    /** Creates the gfx Metal device (if not yet created) and publishes the surface info
     *  used by DeviceGFX when the renderer creates its swapchain. Must run before
     *  Director::setRenderView, whose Renderer::init constructs the DeviceGFX singleton.
     */
    bool setupGfxSurface(void* nativeView);
    void attachTextInput();
    void detachTextInput();

    // the objective-c CCRenderView instance
    void* _nativeView;
};

using GLViewImpl = RenderViewImpl;

NS_CC_END
