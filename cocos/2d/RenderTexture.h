/****************************************************************************
Copyright (c) 2009      Jason Booth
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

#include "2d/Node.h"
#include "2d/Sprite.h"
#include "platform/Image.h"
#include "renderer/GroupCommand.h"
#include "renderer/CustomCommand.h"
#include "renderer/CallbackCommand.h"
#include "renderer/backend/Types.h"

NS_CC_BEGIN

namespace backend
{
class TextureBackend;
class RenderTarget;
}  // namespace backend

class EventCustom;

/**
 * @addtogroup _2d
 * @{
 */

/**
 * @brief RenderTexture is a generic rendering target. To render things into it,
 * simply construct a render target, call begin on it, call visit on any cocos
 * scenes or objects to render them, and call end. For convenience, render texture
 * adds a sprite as it's display child with the results, so you can simply add
 * the render texture to your scene and treat it like any other CocosNode.
 * There are also functions for saving the render texture to disk in PNG or JPG format.
 * @since v0.8.1
 */
class CC_DLL RenderTexture : public Node
{
public:
    /** Legacy notification with the target and output path. It does not report write errors. */
    using SaveFileCallbackType = std::function<void(RenderTexture*, std::string_view)>;

    /** Called on the main thread with (target, path, success). The target is retained
     * through the call. Copy the path if you need it after the callback returns.
     */
    using AsyncSaveFileCallback = std::function<void(RenderTexture*, std::string_view, bool)>;

    /** Initializes a RenderTexture object with width and height in Points and a pixel format( only RGB and RGBA formats
     * are valid ) and depthStencil format.
     *
     * @param w The RenderTexture object width.
     * @param h The RenderTexture object height.
     * @param format In Points and a pixel format( only RGB and RGBA formats are valid ).
     * @param depthStencilFormat The depthStencil format.
     * @param sharedRenderTarget Select whether to use a new or shared render target.
     */
    static cc::IntrusivePtr<RenderTexture> create(int w, int h, backend::PixelFormat format, backend::PixelFormat depthStencilFormat, bool sharedRenderTarget = true);

    /** Creates a RenderTexture object with width and height in Points and a pixel format, only RGB and RGBA formats are
     * valid.
     *
     * @param w The RenderTexture object width.
     * @param h The RenderTexture object height.
     * @param format In Points and a pixel format( only RGB and RGBA formats are valid ).
     * @param sharedRenderTarget Select whether to use a new or shared render target.
     */
    static cc::IntrusivePtr<RenderTexture> create(int w, int h, backend::PixelFormat format, bool sharedRenderTarget = true);

    /** Creates a RenderTexture object with width and height in Points, pixel format is RGBA8888.
     *
     * @param w The RenderTexture object width.
     * @param h The RenderTexture object height.
     * @param sharedRenderTarget Select wether to use a new or shared render target.
     */
    static cc::IntrusivePtr<RenderTexture> create(int w, int h, bool sharedRenderTarget = true);

    // Overrides
    virtual void visit(Renderer* renderer, const Mat4& parentTransform, uint32_t parentFlags) override;

    virtual void draw(Renderer* renderer, const Mat4& transform, uint32_t flags) override;

    /** Starts grabbing. */
    virtual void begin();

    /** Starts rendering to the texture while clearing the texture first.
     * This is more efficient then calling -clear first and then -begin.
     *
     * @param r Red.
     * @param g Green.
     * @param b Blue.
     * @param a Alpha.
     */
    virtual void beginWithClear(float r, float g, float b, float a);

    /** Starts rendering to the texture while clearing the texture first.
     * This is more efficient then calling -clear first and then -begin.
     *
     * @param r Red.
     * @param g Green.
     * @param b Blue.
     * @param a Alpha.
     * @param depthValue The depth Value.
     */
    virtual void beginWithClear(float r, float g, float b, float a, float depthValue);

    /** Starts rendering to the texture while clearing the texture first.
     * This is more efficient then calling -clear first and then -begin.
     *
     * @param r Red.
     * @param g Green.
     * @param b Blue.
     * @param a Alpha.
     * @param depthValue A specified depth value.
     * @param stencilValue A specified stencil value.
     */
    virtual void beginWithClear(float r, float g, float b, float a, float depthValue, int stencilValue);

    /** Ends grabbing.
     * @lua endToLua
     */
    virtual void end();

    /** Clears the texture with a color.
     *
     * @param r Red.
     * @param g Green.
     * @param b Blue.
     * @param a Alpha.
     */
    void clear(float r, float g, float b, float a);

    /** Clears the texture with a specified depth value.
     *
     * @param depthValue A specified depth value.
     */
    virtual void clearDepth(float depthValue);

    /** Clears the texture with a specified stencil value.
     *
     * @param stencilValue A specified stencil value.
     */
    virtual void clearStencil(int stencilValue);

    /** Reads a snapshot of the completed render target. The callback receives null on failure.
     * @param flipImage If true, reverse the pixel rows. Defaults to the native readback order.
     * @js NA
     */
    void newImage(std::function<void(cc::IntrusivePtr<Image>)> imageCallback, bool flipImage = false);

    /** Queue a legacy save with premultiplication removed when present.
     * @see saveToFile() for timing and callback semantics.
     */
    bool saveToFileAsNonPMA(std::string_view filename, bool isRGBA = true, SaveFileCallbackType = nullptr);

    /** Queue a PNG or JPEG save relative to the writable directory. During rendering
     * the legacy path reads the last completed contents, encodes the file and calls
     * the optional callback with (target, path), even if saving failed. Newly queued
     * draws may be absent. Use saveToFileAsync() to capture a specific draw on Vulkan, Metal or GLES 3.
     * @return True if queued. File creation may still fail.
     */
    bool saveToFile(std::string_view filename, bool isRGBA = true, SaveFileCallbackType = nullptr);

    /** @overload Specify PNG or JPG and use a matching filename extension. */
    bool saveToFileAsNonPMA(std::string_view fileName,
                            Image::Format format,
                            bool isRGBA,
                            SaveFileCallbackType callback);

    /** @overload Specify PNG or JPG and use a matching filename extension. */
    bool saveToFile(std::string_view filename,
                    Image::Format format,
                    bool isRGBA                   = true,
                    SaveFileCallbackType callback = nullptr);

    /** Save the pixels at this point in the render command stream.
     *
     * Call on the main thread after end() and before the next draw to this target.
     * Vulkan, Metal and GLES 3 copy the attachment with the frame. A worker encodes and writes the
     * file once the GPU finishes. Each outstanding request owns its readback storage.
     * Limit the submission rate or outstanding count to control memory usage.
     *
     * @param filename A .png or .jpg name relative to FileUtils::getWritablePath().
     *                 Create any subdirectories first. The extension selects the encoder.
     * @param isRGBA Keep alpha in PNG output (default true). JPEG always writes RGB.
     *               Dropping alpha preserves the stored RGB values.
     * @param callback Optional (target, path, success) notification on a later main-thread
     *                 update, in request order. Failed copies and encoder errors report
     *                 false. Pausing delays delivery. Shutdown drains submitted writes
     *                 without dispatching pending callbacks.
     * @return True if accepted. On false no callback is scheduled. Other backends,
     *         unsupported names and invalid attachments can be rejected immediately.
     * @note Requires a copyable, single-sample RGBA8 color attachment with one layer
     *       and one mip level. Use distinct filenames to keep multiple snapshots.
     * @see saveToFileAsNonPMAAsync()
     */
    bool saveToFileAsync(std::string_view filename, bool isRGBA = true, AsyncSaveFileCallback callback = nullptr);

    /** Save with straight RGB values when the source texture is marked premultiplied.
     * The worker converts its private copy before encoding, even for RGB output.
     * The source texture and its alpha flag are unchanged.
     *
     * @param filename A .png or .jpg name relative to the writable directory.
     * @param isRGBA Keep alpha for PNG (default true). JPEG always writes RGB.
     * @param callback Optional main-thread notification with (target, path, success).
     * @return True if accepted. A rejected request has no callback.
     * @see saveToFileAsync() for ordering, backend requirements and shutdown behavior.
     */
    bool saveToFileAsNonPMAAsync(std::string_view filename, bool isRGBA = true, AsyncSaveFileCallback callback = nullptr);

    /** Listen "come to background" message, and save render texture.
     * It only has effect on Android.
     *
     * @param event Event Custom.
     */
    void listenToBackground(EventCustom* event);

    /** Listen "come to foreground" message and restore the frame buffer object.
     * It only has effect on Android.
     *
     * @param event Event Custom.
     */
    void listenToForeground(EventCustom* event);

    /** Valid when "autoDraw" is true.
     *
     * @return Clear flags.
     */
    inline ClearFlag getClearFlags() const { return _clearFlags; }

    /** Set flags.
     *
     * @param clearFlags set clear flags.
     */
    void setClearFlags(ClearFlag clearFlags);

    /** Clear color value. Valid only when "autoDraw" is true.
     *
     * @return Color value.
     */
    inline const Color4F& getClearColor() const { return _clearColor; }

    /** Set color value.
     *
     * @param clearColor Color value.
     */
    inline void setClearColor(const Color4F& clearColor) { _clearColor = clearColor; }

    /** Value for clearDepth. Valid only when "autoDraw" is true.
     *
     * @return Value for clearDepth.
     */
    inline float getClearDepth() const { return _clearDepth; }

    /** Set Value for clearDepth.
     *
     * @param clearDepth Value for clearDepth.
     */
    inline void setClearDepth(float clearDepth) { _clearDepth = clearDepth; }

    /** Value for clear Stencil. Valid only when "autoDraw" is true.
     *
     * @return Value for clear Stencil.
     */
    inline int getClearStencil() const { return _clearStencil; }

    /** Set Value for clear Stencil.
     *
     * @param clearStencil Value for clear Stencil.
     */
    inline void setClearStencil(int clearStencil) { _clearStencil = clearStencil; }

    /** When enabled, it will render its children into the texture automatically. Disabled by default for compatibility
     * reasons. Will be enabled in the future.
     *
     * @return Return the autoDraw value.
     */
    inline bool isAutoDraw() const { return _autoDraw; }

    /** Set a valve to control whether or not render its children into the texture automatically.
     *
     * @param isAutoDraw Whether or not render its children into the texture automatically.
     */
    inline void setAutoDraw(bool isAutoDraw) { _autoDraw = isAutoDraw; }

    /** Gets the Sprite being used.
     *
     * @return A Sprite.
     */
    inline Sprite* getSprite() const { return _sprite; }

    inline backend::RenderTarget* getRenderTarget() const { return _renderTarget; }

    /** Sets the Sprite being used.
     *
     * @param sprite A Sprite.
     */
    void setSprite(Sprite* sprite);

    /** Flag: Use stack matrix computed from scene hierarchy or generate new modelView and projection matrix.
     *
     * @param keepMatrix Whether or not use stack matrix computed from scene hierarchy or generate new modelView and
     * projection matrix.
     * @js NA
     */
    inline void setKeepMatrix(bool keepMatrix) { _keepMatrix = keepMatrix; }
    /**Used for grab part of screen to a texture.
     * @param rtBegin The position of renderTexture on the fullRect.
     * @param fullRect The total size of screen.
     * @param fullViewport The total viewportSize.
     */
    void setVirtualViewport(const Vec2& rtBegin, const Rect& fullRect, const Rect& fullViewport);

    /** Check if the render target is shared
     *
     * @return Returns true if this using a shared render target.
     */
    bool isSharedRenderTarget() const;

public:
    /** FIXME: should be protected.
     * but due to a bug in PowerVR + Android,
     * the constructor is public again.
     * @js ctor
     */
    RenderTexture();

    /**
     * @js NA
     * @lua NA
     */
    virtual ~RenderTexture();
    /** Initializes a RenderTexture object with width and height in Points and a pixel format, only RGB and RGBA formats
     * are valid.
     *
     * @param w The RenderTexture object width.
     * @param h The RenderTexture object height.
     * @param format In Points and a pixel format( only RGB and RGBA formats are valid ).
     * @param sharedRenderTarget Select whether to use a new or shared render target.
     * @return If succeed, it will return true.
     */
    bool initWithWidthAndHeight(int w, int h, backend::PixelFormat format, bool sharedRenderTarget = true);
    /** Initializes a RenderTexture object with width and height in Points and a pixel format( only RGB and RGBA formats
     * are valid ) and depthStencil format.
     *
     * @param w The RenderTexture object width.
     * @param h The RenderTexture object height.
     * @param format In Points and a pixel format( only RGB and RGBA formats are valid ).
     * @param depthStencilFormat The depthStencil format.
     * @param sharedRenderTarget Select whether to use a new or shared render target.
     * @return If succeed, it will return true.
     */
    bool initWithWidthAndHeight(int w,
                                int h,
                                backend::PixelFormat format,
                                backend::PixelFormat depthStencilFormat,
                                bool sharedRenderTarget = true);

protected:
    virtual void
    beginWithClear(float r, float g, float b, float a, float depthValue, int stencilValue, ClearFlag flags);
    // renderer caches and callbacks
    void onBegin();
    void onEnd();
    void clearColorAttachment();

    bool _keepMatrix = false;
    Rect _rtTextureRect;
    Rect _fullRect;
    Rect _fullviewPort;

    Viewport _oldViewport;

    Texture2D* _texture2D           = nullptr;
    Texture2D* _depthStencilTexture = nullptr;

    backend::RenderTarget* _renderTarget    = nullptr;
    backend::RenderTarget* _oldRenderTarget = nullptr;
    RenderTargetFlag _renderTargetFlags{};

    cc::IntrusivePtr<Image> _UITextureImage;
    backend::PixelFormat _pixelFormat = backend::PixelFormat::RGBA8;

    Color4F _clearColor;
    float _clearDepth     = 1.f;
    int _clearStencil     = 0;
    bool _autoDraw        = false;
    ClearFlag _clearFlags = ClearFlag::NONE;

    /** The Sprite being used.
     The sprite, by default, will use the following blending function: BlendFactor::ONE,
     BlendFactor::ONE_MINUS_SRC_ALPHA. The blending function can be changed in runtime by calling:
     - renderTexture->getSprite()->setBlendFunc((BlendFunc){BlendFactor::ONE, BlendFactor::ONE_MINUS_SRC_ALPHA});
     */
    Sprite* _sprite = nullptr;

    //CallbackCommand _beginCommand;
    //CallbackCommand _endCommand;

    //CallbackCommand _beforeClearAttachmentCommand;
    //CallbackCommand _afterClearAttachmentCommand;

    Mat4 _oldTransMatrix, _oldProjMatrix;
    Mat4 _transformMatrix, _projectionMatrix;

private:
    friend class Director;
    static void processFileSaves(bool closing);
    bool queueFileSave(std::string_view name, Image::Format format, bool isRGBA, bool nonPMA, SaveFileCallbackType callback);
    bool queueAsyncFileSave(std::string_view name, bool isRGBA, bool nonPMA, AsyncSaveFileCallback callback);
    CC_DISALLOW_COPY_AND_ASSIGN(RenderTexture);
};

// end of textures group
/// @}

NS_CC_END
