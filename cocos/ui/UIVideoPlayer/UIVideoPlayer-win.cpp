/****************************************************************************
 Copyright (c) 2014-2016 Chukong Technologies Inc.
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

#include "ui/UIVideoPlayer/UIVideoPlayer.h"

#if CC_ENABLE_VIDEO_PLATFORM && (CC_TARGET_PLATFORM == CC_PLATFORM_WIN32)
    #include <algorithm>
    #include <climits>
    #include <memory>
    #include <mutex>
    #include <vector>
    #include <string>
    #include <cmath>
    #include <limits>
    #include "base/Scheduler.h"
    #include "base/EventDispatcher.h"
    #include "base/EventListenerCustom.h"
    #include "base/RefPtr.h"
    #include "ui/UIVideoPlayer/VideoPlayerEventQueue.h"
    #include "base/Director.h"
    #include "platform/FileUtils.h"
    #include "ui/UIVideoPlayer/MFMediaPlayer.h"
    #include "ntcvt/ntcvt.hpp"
    #include "2d/Sprite.h"
    #include "renderer/Texture2D.h"
    #include "renderer/ccShaders.h"
    #include "renderer/backend/ProgramManager.h"
    #include "renderer/backend/ProgramState.h"

    #undef ERROR  // windows.h defines ERROR after UIVideoPlayer.h

USING_NS_CC;
using namespace cc::ui;

namespace
{
// One texture per frame. YUY2 packs Y0/U/Y1/V in RGBA, NV12 packs Y rows
// followed by interleaved UV rows in R8. Never interpolate across packed channels.
constexpr char VIDEO_FRAG[] = R"(
#ifdef GL_ES
precision highp float;
precision highp int;
#endif
layout(location=0) in vec4 v_fragmentColor;
layout(location=1) in vec2 v_texCoord;
layout(binding=2) uniform sampler2D u_texture;
layout(location=0) out vec4 cc_FragColor;

void main()
{
#ifdef VIDEO_RGB32
    vec3 rgb = texture(u_texture, v_texCoord).bgr;
#else
    ivec2 size = textureSize(u_texture, 0);
    vec2 pos = v_texCoord * vec2(size);
    ivec2 p = clamp(ivec2(pos), ivec2(0), size - 1);
#ifdef VIDEO_NV12
    ivec2 uv = ivec2(p.x / 2 * 2, size.y * 2 / 3 + p.y / 2);
    vec3 yuv = vec3(texelFetch(u_texture, p, 0).r,
                    texelFetch(u_texture, uv, 0).r,
                    texelFetch(u_texture, uv + ivec2(1, 0), 0).r);
#else
    vec4 pair = texelFetch(u_texture, p, 0);
    vec3 yuv = vec3(fract(pos.x) < 0.5 ? pair.r : pair.b, pair.g, pair.a);
#endif
    yuv -= vec3(16.0, 128.0, 128.0) / 255.0;
#ifdef VIDEO_BT601
    vec3 rgb = mat3(1.164384, 1.164384, 1.164384,
                    0.0, -0.391762, 2.017232,
                    1.596027, -0.812968, 0.0) * yuv;
#else
    vec3 rgb = mat3(1.164384, 1.164384, 1.164384,
                    0.0, -0.213249, 2.112402,
                    1.792741, -0.532909, 0.0) * yuv;
#endif
#endif
    cc_FragColor = v_fragmentColor * vec4(rgb, 1.0);
}
)";

struct VideoLayout
{
    int width;
    int height;
    int visibleWidth;
    int visibleHeight;
    PixelFormat format;
    uint32_t program;
    const char* define;
};

bool getVideoLayout(MFMediaPlayer* player, size_t bytes, VideoLayout& layout)
{
    const size_t width = player->GetVideoWidth();
    const size_t height = player->GetVideoHeight();
    const auto type = player->GetVideoOutputFormat();
    if (!width || !height || !bytes || bytes > INT_MAX || width > INT_MAX || height > INT_MAX)
        return false;
    const bool nv12 = type == MFVideoFormat_NV12;
    const bool yuy2 = type == MFVideoFormat_YUY2;
    if (!nv12 && !yuy2 && type != MFVideoFormat_RGB32)
        return false;
    if (((nv12 || yuy2) && (width & 1)) || (nv12 && (height & 1)))
        return false;

    const auto visibleWidth = yuy2 ? width / 2 : width;
    const auto bytesPerTexel = nv12 ? 1U : 4U;
    const auto rows = nv12 ? height * 3 / 2 : height;
    // MF can pad decoded frames to a macroblock boundary. Match the actual
    // sample length before allowing Texture2D to copy width * height texels.
    for (const size_t pitch : {width, (width + 15u) & ~size_t(15)})
    {
        const size_t textureWidth = yuy2 ? pitch / 2 : pitch;
        const auto stride = textureWidth * bytesPerTexel;
        if (bytes % stride || bytes / stride < rows) continue;
        const auto textureHeight = bytes / stride;
        if (nv12 && textureHeight % 3) continue;
        layout = {static_cast<int>(textureWidth), static_cast<int>(textureHeight),
                  static_cast<int>(visibleWidth), static_cast<int>(height),
                  nv12 ? PixelFormat::L8 : PixelFormat::RGBA8,
                  nv12 ? 0x0fe2bc98U : yuy2 ? 0x0fe2bc99U : 0x0fe2bc9aU,
                  nv12 ? "#define VIDEO_NV12\n" : yuy2 ? "" : "#define VIDEO_RGB32\n"};
        return true;
    }
    return false;
}

using PlayerEventQueue = cc::ui::detail::VideoPlayerEventQueue<VideoPlayer, VideoPlayer::EventType>;

struct VideoSampleBuffer
{
    std::vector<uint8_t> data;
    std::mutex mutex;
    bool dirty = false;
};

struct PrivateVideoDescriptor
{
    MFMediaPlayer* _vplayer = nullptr;
    Sprite* _vrender        = nullptr;

    std::shared_ptr<VideoSampleBuffer> _samples = std::make_shared<VideoSampleBuffer>();
    std::shared_ptr<PlayerEventQueue> _events;
    Scheduler* _scheduler = nullptr;
    EventListenerCustom* _resetListener = nullptr;

    EventListenerCustom* _backgroundListener = nullptr;
    EventListenerCustom* _foregroundListener = nullptr;
    bool _resumeAfterBackground = false;
    bool _inLifecycle = false;
    bool _scaleDirty = false;

    int _videoWidth  = 0;
    int _videoHeight = 0;

    Vec2 _originalViewSize;

    void resetSamples()
    {
        // A sampler may outlive its session briefly. Its weak buffer belongs to
        // that session only, so late samples cannot overwrite a replacement.
        _samples = std::make_shared<VideoSampleBuffer>();
        if (!_vplayer) return;
        const std::weak_ptr<VideoSampleBuffer> samples = _samples;
        _vplayer->SampleEvent = [samples](uint8_t* buffer, size_t len) {
            if (auto state = samples.lock())
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                state->data.assign(buffer, buffer + len);
                state->dirty = true;
            }
        };
    }

    void closePlayer(VideoPlayer* owner)
    {
        _resumeAfterBackground = false;
        if (_vplayer) _vplayer->Close();
        resetSamples();
        if (_vrender)
        {
            owner->removeProtectedChild(_vrender);
            _vrender = nullptr;
        }
    }

    bool present(VideoPlayer* owner, const std::vector<uint8_t>& data)
    {
        VideoLayout layout;
        if (!getVideoLayout(_vplayer, data.size(), layout))
            return false;
        cc::IntrusivePtr<Texture2D> texture{_vrender ? _vrender->getTexture() : new Texture2D()};
        if (_vrender && (texture->getPixelsWide() != layout.width || texture->getPixelsHigh() != layout.height))
            return false;
        if (!texture->updateWithData(data.data(), data.size(), layout.format, layout.format,
                                     layout.width, layout.height, false))
            return false;
        if (!_vrender)
        {
            auto* manager = ProgramManager::getInstance();
            const bool bt601 = _vplayer->UsesBT601() && _vplayer->GetVideoOutputFormat() != MFVideoFormat_RGB32;
            const auto programID = layout.program + (bt601 ? 4U : 0U);
            manager->registerCustomProgramFactory(programID, positionTextureColor_vert,
                std::string(layout.define) + (bt601 ? "#define VIDEO_BT601\n" : "") + VIDEO_FRAG,
                VertexLayoutHelper::setupSprite);
            auto* program = manager->getCustomProgram(programID);
            if (!program) return false;
            const auto scale = Director::getInstance()->getContentScaleFactor();
            auto sprite = Sprite::createWithTexture(texture.get(),
                Rect(0, 0, layout.visibleWidth / scale, layout.visibleHeight / scale));
            if (!sprite || !sprite->setProgramState(cc::IntrusivePtr{new backend::ProgramState(program)}))
                return false;
            sprite->setFlippedY(_vplayer->GetVideoOutputFormat() == MFVideoFormat_RGB32);
            _videoWidth = _vplayer->GetVideoWidth();
            _videoHeight = _vplayer->GetVideoHeight();
            owner->addProtectedChild(sprite.get());
            _vrender = sprite.get();
            _scaleDirty = true;
        }
        return true;
    }

    void rescaleTo(VideoPlayer* videoView)
    {
        const auto& view = videoView->getContentSize();
        const auto& sprite = _vrender->getContentSize();
        auto size = view;
        if (videoView->isKeepAspectRatioEnabled())
        {
            const auto scale = (std::min)(view.x / _videoWidth, view.y / _videoHeight);
            size = Vec2(_videoWidth * scale, _videoHeight * scale);
        }
        _vrender->setScale(size.x / sprite.x, size.y / sprite.y);
        _vrender->setPosition(view.x * 0.5f, view.y * 0.5f);
        _vrender->setVisible(size.x > 0 && size.y > 0);
        _scaleDirty = false;
    }
};
}  // namespace

VideoPlayer::VideoPlayer()
    : _fullScreenDirty(false)
    , _fullScreenEnabled(false)
    , _keepAspectRatioEnabled(false)
    , _videoPlayerIndex(-1)
    , _eventCallback(nullptr)
    , _isPlaying(false)
    , _isLooping(false)
    , _isUserInputEnabled(true)
    , _styleType(StyleType::DEFAULT)
{

    auto pvd      = new PrivateVideoDescriptor{};
    _videoContext = pvd;
    pvd->_scheduler = _director->getScheduler();
    pvd->_scheduler->retain();
    pvd->_events = PlayerEventQueue::create(this, [](VideoPlayer* owner,
        const PlayerEventQueue::Callback& callback, EventType event) {
        cc::IntrusivePtr<VideoPlayer> keepAlive(owner);
        if (event == EventType::PLAYING && owner->_isPlaying) return;
        owner->_isPlaying = event == EventType::PLAYING;
        if (callback) callback(owner, event);
    });
    const std::weak_ptr<PlayerEventQueue> events = pvd->_events;
    pvd->_resetListener = _eventDispatcher->addCustomEventListener(Director::EVENT_RESET,
        [this](EventCustom*) {
            cc::IntrusivePtr<VideoPlayer> keepAlive(this);
            const auto state = static_cast<PrivateVideoDescriptor*>(_videoContext);
            state->_events->shutdown();
            _isPlaying = false;
            if (state->_vplayer) state->_vplayer->Shutdown();
            state->_samples = std::make_shared<VideoSampleBuffer>();
        });
    #if CC_VIDEOPLAYER_DEBUG_DRAW
    auto debugDrawNode = DrawNode::create();
    _debugDrawNode = debugDrawNode.get();
    addChild(_debugDrawNode);
    #endif

    // The backend callbacks are installed before opening a session. SessionEvent
    // is immutable; SampleEvent changes only after Close has detached the old
    // session. Neither producer captures a VideoPlayer or its descriptor.
    const auto hr = MFMediaPlayer::CreateInstance(&pvd->_vplayer);
    if (FAILED(hr))
    {
        cc::log("Create VideoPlayer backend failed, hr=%d", (int)hr);
        return;
    }
    pvd->_backgroundListener = _eventDispatcher->addCustomEventListener("renderview_window_iconified",
        [pvd](EventCustom*) {
            const auto state = pvd->_vplayer->GetState();
            if (state == MFPlayerState::Started || state == MFPlayerState::OpenPending)
                pvd->_resumeAfterBackground = SUCCEEDED(pvd->_vplayer->Pause());
        });
    pvd->_foregroundListener = _eventDispatcher->addCustomEventListener("renderview_window_uniconified",
        [pvd](EventCustom*) {
            if (pvd->_resumeAfterBackground)
            {
                pvd->_resumeAfterBackground = false;
                pvd->_vplayer->Play();
            }
        });
    pvd->resetSamples();
    auto scheduler = pvd->_scheduler;
    pvd->_vplayer->SessionEvent = [events, scheduler](int event) {
        EventType notification;
        switch (event)
        {
        case MESessionStarted: notification = EventType::PLAYING; break;
        case MESessionPaused: notification = EventType::PAUSED; break;
        case MESessionStopped: notification = EventType::STOPPED; break;
        case MESessionEnded: notification = EventType::COMPLETED; break;
        case MEError: notification = EventType::ERROR; break;
        default: return;
        }
        if (auto queue = events.lock())
            queue->post(notification, [scheduler](PlayerEventQueue::Task task) {
                scheduler->performFunctionInCocosThread(std::move(task));
            });
    };
}

bool VideoPlayer::init()
{
    const auto pvd = static_cast<PrivateVideoDescriptor*>(_videoContext);
    return pvd && pvd->_vplayer && Widget::init();
}

VideoPlayer::~VideoPlayer()
{
    auto pvd = static_cast<PrivateVideoDescriptor*>(_videoContext);
    if (!pvd) return;
    // Stop accepting work before closing the media session. In-flight producers
    // can only hold shared sample/notification state, never this descriptor.
    pvd->_events->shutdown();
    _eventDispatcher->removeEventListener(pvd->_resetListener);
    if (pvd->_backgroundListener) _eventDispatcher->removeEventListener(pvd->_backgroundListener);
    if (pvd->_foregroundListener) _eventDispatcher->removeEventListener(pvd->_foregroundListener);
    if (pvd->_vplayer)
    {
        pvd->_vplayer->Shutdown();
        pvd->_vplayer->Release();
    }
    removeAllProtectedChildren();
    pvd->_scheduler->release();
    delete pvd;
    _videoContext = nullptr;
}

void VideoPlayer::setFileName(std::string_view fileName)
{
    auto fullPath = FileUtils::getInstance()->fullPathForFilename(fileName);
    if (fullPath != _videoURL)
    {
        const auto state = static_cast<PrivateVideoDescriptor*>(_videoContext);
        state->closePlayer(this);
        state->_events->invalidate();
        _isPlaying = false;
        _videoURL = std::move(fullPath);
    }
    _videoSource = VideoPlayer::Source::FILENAME;
}

void VideoPlayer::setURL(std::string_view videoUrl)
{
    if (_videoURL != videoUrl)
    {
        const auto state = static_cast<PrivateVideoDescriptor*>(_videoContext);
        state->closePlayer(this);
        state->_events->invalidate();
        _isPlaying = false;
        _videoURL = videoUrl;
    }
    _videoSource = VideoPlayer::Source::URL;
}

void VideoPlayer::setLooping(bool looping)
{
    _isLooping = looping;

    auto pvd = (PrivateVideoDescriptor*)_videoContext;
    if (pvd->_vplayer)
        pvd->_vplayer->SetLooping(looping);
}

void VideoPlayer::setUserInputEnabled(bool enableInput)
{
    _isUserInputEnabled = enableInput;
}

void VideoPlayer::setStyle(StyleType style)
{
    _styleType = style;
}

void VideoPlayer::draw(Renderer* renderer, const Mat4& transform, uint32_t flags)
{
    cc::ui::Widget::draw(renderer, transform, flags);

    const auto state = static_cast<PrivateVideoDescriptor*>(_videoContext);
    std::vector<uint8_t> sample;
    {
        std::lock_guard<std::mutex> lock(state->_samples->mutex);
        if (state->_samples->dirty)
        {
            state->_samples->dirty = false;
            sample.swap(state->_samples->data);
        }
    }
    if (!sample.empty() && !state->present(this, sample))
    {
        state->closePlayer(this);
        state->_events->invalidate();
        onPlayEvent(static_cast<int>(EventType::ERROR));
        return;
    }
    if (state->_vrender && (state->_scaleDirty || (flags & FLAGS_TRANSFORM_DIRTY)))
        state->rescaleTo(this);

    #if CC_VIDEOPLAYER_DEBUG_DRAW
    const auto size = getContentSize();
    _debugDrawNode->clear();
    Point vertices[4] = {Point::ZERO, Point(size.width, 0), Point(size.width, size.height), Point(0, size.height)};
    _debugDrawNode->drawPoly(vertices, 4, true, Color4F(1.0, 1.0, 1.0, 1.0));
    #endif
}

void VideoPlayer::setContentSize(const Size& contentSize)
{
    Widget::setContentSize(contentSize);
    auto* state = static_cast<PrivateVideoDescriptor*>(_videoContext);
    state->_originalViewSize = contentSize;
    state->_scaleDirty = true;
}

void VideoPlayer::setFullScreenEnabled(bool enabled)
{
    if (_fullScreenEnabled != enabled)
    {
        _fullScreenEnabled = enabled;

        auto pvd = reinterpret_cast<PrivateVideoDescriptor*>(_videoContext);
        pvd->_scaleDirty = true;
        Widget::setContentSize(enabled ? _director->getRenderView()->getFrameSize() : pvd->_originalViewSize);
    }
}

bool VideoPlayer::isFullScreenEnabled() const
{
    return _fullScreenEnabled;
}

void VideoPlayer::setKeepAspectRatioEnabled(bool enable)
{
    if (_keepAspectRatioEnabled != enable)
    {
        _keepAspectRatioEnabled                                               = enable;
        reinterpret_cast<PrivateVideoDescriptor*>(_videoContext)->_scaleDirty = true;
    }
}

void VideoPlayer::setPlayRate(float fRate)
{
    if (!std::isfinite(fRate)) return;
    _playRate = fRate;
    if (!_videoURL.empty())
    {
        auto vplayer = reinterpret_cast<PrivateVideoDescriptor*>(_videoContext)->_vplayer;
        if (vplayer)
            vplayer->SetRate(fRate);
    }
}

void VideoPlayer::play()
{
    if (_videoURL.empty())
    {
        onPlayEvent(static_cast<int>(EventType::ERROR));
        return;
    }
    {
        auto vplayer = reinterpret_cast<PrivateVideoDescriptor*>(_videoContext)->_vplayer;
        if (vplayer)
        {
            switch (vplayer->GetState())
            {
            case MFPlayerState::Closed:
            case MFPlayerState::Ready:
            {
                static_cast<PrivateVideoDescriptor*>(_videoContext)->resetSamples();
                vplayer->SetPlayOnOpen(TRUE);
                const auto hr = vplayer->OpenURL(ntcvt::from_chars(_videoURL).c_str());
                if (FAILED(hr)) onPlayEvent(static_cast<int>(EventType::ERROR));
                else vplayer->SetRate(_playRate);
                break;
            }
            default:
                vplayer->Play();
            }
        }
    }
}

void VideoPlayer::pause()
{
    const auto state = static_cast<PrivateVideoDescriptor*>(_videoContext);
    if (state->_inLifecycle) return Widget::pause();
    state->_resumeAfterBackground = false;
    if (!_videoURL.empty())
    {
        auto vplayer = reinterpret_cast<PrivateVideoDescriptor*>(_videoContext)->_vplayer;
        if (vplayer)
            vplayer->Pause();
    }
}

void VideoPlayer::resume()
{
    if (static_cast<PrivateVideoDescriptor*>(_videoContext)->_inLifecycle) return Widget::resume();
    if (!_videoURL.empty())
    {
        auto vplayer = reinterpret_cast<PrivateVideoDescriptor*>(_videoContext)->_vplayer;
        if (vplayer)
        {
            switch (vplayer->GetState())
            {
            case MFPlayerState::OpenPending:
            case MFPlayerState::Stopped:
            case MFPlayerState::Paused:
                vplayer->Play();
            }
        }
    }
}

void VideoPlayer::stop()
{
    const auto state = static_cast<PrivateVideoDescriptor*>(_videoContext);
    state->_resumeAfterBackground = false;
    if (_videoURL.empty() || !state->_vplayer) return;
    if (state->_vplayer->GetState() == MFPlayerState::OpenPending)
    {
        // No playback to stop yet. Cancel the open and discard any work that
        // raced with Close, otherwise a late topology-ready event can autoplay.
        state->closePlayer(this);
        state->_events->invalidate();
        onPlayEvent(static_cast<int>(EventType::STOPPED));
        return;
    }
    state->_vplayer->Stop();
}

void VideoPlayer::seekTo(float sec)
{
    if (!std::isfinite(sec) || sec < 0 ||
        static_cast<double>(sec) * 10000000.0 >= static_cast<double>(std::numeric_limits<MFTIME>::max())) return;
    if (!_videoURL.empty())
    {
        auto vplayer = reinterpret_cast<PrivateVideoDescriptor*>(_videoContext)->_vplayer;
        if (vplayer)
            vplayer->SetPosition(static_cast<MFTIME>(static_cast<double>(sec) * 10000000.0));
    }
}

bool VideoPlayer::isPlaying() const
{
    return _isPlaying;
}

bool VideoPlayer::isLooping() const
{
    return _isLooping;
}

bool VideoPlayer::isUserInputEnabled() const
{
    return _isUserInputEnabled;
}

void VideoPlayer::setVisible(bool visible)
{
    cc::ui::Widget::setVisible(visible);
}

void VideoPlayer::onEnter()
{
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    const auto state = static_cast<PrivateVideoDescriptor*>(_videoContext);
    state->_events->activate(this);
    state->_inLifecycle = true;
    Widget::onEnter();
    state->_inLifecycle = false;
}

void VideoPlayer::onExit()
{
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    const auto state = static_cast<PrivateVideoDescriptor*>(_videoContext);
    state->_events->deactivate();
    state->closePlayer(this);
    _isPlaying = false;
    state->_inLifecycle = true;
    Widget::onExit();
    state->_inLifecycle = false;
}

void VideoPlayer::addEventListener(const VideoPlayer::ccVideoPlayerCallback& callback)
{
    static_cast<PrivateVideoDescriptor*>(_videoContext)->_events->setCallback(callback);
}

void VideoPlayer::onPlayEvent(int event)
{
    if (event < static_cast<int>(EventType::PLAYING) || event > static_cast<int>(EventType::ERROR)) return;
    auto pvd = static_cast<PrivateVideoDescriptor*>(_videoContext);
    pvd->_events->post(static_cast<EventType>(event), [pvd](PlayerEventQueue::Task task) {
        pvd->_scheduler->performFunctionInCocosThread(std::move(task));
    });
}

cc::IntrusivePtr<cc::ui::Widget> VideoPlayer::createCloneInstance()
{
    return VideoPlayer::create();
}

void VideoPlayer::copySpecialProperties(Widget* widget)
{
    const auto model = dynamic_cast<VideoPlayer*>(widget);
    if (!model) return;
    setLooping(model->_isLooping);
    setUserInputEnabled(model->_isUserInputEnabled);
    setStyle(model->_styleType);
    setKeepAspectRatioEnabled(model->_keepAspectRatioEnabled);
    setFullScreenEnabled(model->_fullScreenEnabled);
    if (model->_videoSource == Source::FILENAME) setFileName(model->_videoURL);
    else setURL(model->_videoURL);
    setPlayRate(model->_playRate);
    static_cast<PrivateVideoDescriptor*>(_videoContext)->_events->setCallback(
        static_cast<PrivateVideoDescriptor*>(model->_videoContext)->_events->getCallback());
}

#endif
