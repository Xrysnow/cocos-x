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

// No Available on tvOS
#if CC_ENABLE_VIDEO_PLATFORM && CC_TARGET_PLATFORM == CC_PLATFORM_IOS && !defined(CC_TARGET_OS_TVOS)

using namespace cc::ui;
//-------------------------------------------------------------------------------------

    #include "platform/ios/CCRenderView-ios.h"
#    import <AVKit/AVPlayerViewController.h>
#    import <CoreMedia/CMTime.h>
    #include "base/Director.h"
    #include "base/RefPtr.h"
    #include <cmath>
    #include <limits>
    #include "platform/FileUtils.h"

static char itemStatusContext;
static constexpr int32_t seekTimescale = 600;

@interface UIVideoViewWrapperIos : NSObject

typedef NS_ENUM(NSInteger, PlayerbackState) {
    PlayerbackStateUnknown = 0,
    PlayerbackStatePaused,
    PlayerbackStopped,
    PlayerbackStatePlaying,
    PlayerbackStateCompleted,
    PlayerbackStateFailed
};

@property(assign, nonatomic) AVPlayerViewController* playerController;

- (void)setFrame:(int)left:(int)top:(int)width:(int)height;
- (void)setURL:(int)videoSource:(std::string&)videoUrl;
- (void)play;
- (void)pause;
- (void)resume;
- (void)stop;
- (void)seekTo:(float)sec;
- (void)setVisible:(BOOL)visible;
- (void)setKeepRatioEnabled:(BOOL)enabled;
- (void)setFullScreenEnabled:(BOOL)enabled;
- (BOOL)isFullScreenEnabled;
- (void)showPlaybackControls:(BOOL)value;
- (void)setRepeatEnabled:(BOOL)enabled;
- (void)setUserInteractionEnabled:(BOOL)userInteractionEnabled;

- (id)init:(void*)videoPlayer;
- (void)videoFinished:(NSNotification*)notification;
- (void)invalidate;

@end

@implementation UIVideoViewWrapperIos {
    int _left;
    int _top;
    int _width;
    int _height;
    BOOL _keepRatioEnabled;
    BOOL _repeatEnabled;
    BOOL _resumeWhenActive;
    BOOL _showPlaybackControls;
    BOOL _userInteractionEnabled;
    PlayerbackState _state;
    VideoPlayer* _videoPlayer;
}

- (id)init:(void*)videoPlayer
{
    if (self = [super init])
    {
        self.playerController = [AVPlayerViewController new];
        if (!self.playerController) { [self release]; return nil; }

        [self setRepeatEnabled:FALSE];
        [self showPlaybackControls:TRUE];
        [self setUserInteractionEnabled:TRUE];
        [self setKeepRatioEnabled:FALSE];

        _videoPlayer = (VideoPlayer*)videoPlayer;
        _state       = PlayerbackStateUnknown;
    }

    return self;
}

- (void)invalidate
{
    _videoPlayer = nullptr;
    [self clean];
}

- (void)dealloc
{
    [self invalidate];
    [self.playerController release];
    [super dealloc];
}

- (void)clean
{
    [self removePlayerEventListener];
    [self.playerController.player pause];
    self.playerController.player = nil;
    _state = PlayerbackStateUnknown;
    _resumeWhenActive = NO;
    [self.playerController.view removeFromSuperview];
}

- (void)setFrame:(int)left:(int)top:(int)width:(int)height
{
    _left   = left;
    _width  = width;
    _top    = top;
    _height = height;
    [self.playerController.view setFrame:CGRectMake(left, top, width, height)];
}

- (void)setFullScreenEnabled:(BOOL)enabled
{
    // AVPlayerViewController doesn't provide API to enable fullscreen. But you can toggle
    // fullsreen by the playback controllers.
}

- (BOOL)isFullScreenEnabled
{
    return false;
}

- (void)showPlaybackControls:(BOOL)value
{
    _showPlaybackControls                       = value;
    self.playerController.showsPlaybackControls = value;
}

- (void)setRepeatEnabled:(BOOL)enabled
{
    _repeatEnabled = enabled;
    if (self.playerController.player)
    {
        if (_repeatEnabled)
            self.playerController.player.actionAtItemEnd = AVPlayerActionAtItemEndNone;
        else
            self.playerController.player.actionAtItemEnd = AVPlayerActionAtItemEndPause;
    }
}

- (void)setUserInteractionEnabled:(BOOL)userInteractionEnabled
{
    _userInteractionEnabled                           = userInteractionEnabled;
    self.playerController.view.userInteractionEnabled = _userInteractionEnabled;
}

- (void)setURL:(int)videoSource:(std::string&)videoUrl
{
    const bool stopped = _state == PlayerbackStatePlaying || _state == PlayerbackStatePaused;
    [self clean];

    NSString* path = [[[NSString alloc] initWithBytes:videoUrl.data()
                                             length:videoUrl.size()
                                           encoding:NSUTF8StringEncoding] autorelease];
    NSURL* url = nil;
    if (path.length)
        url = videoSource == 1 ? [NSURL URLWithString:path] : [NSURL fileURLWithPath:path];
    if (url.scheme.length)
        self.playerController.player = [[[AVPlayer alloc] initWithURL:url] autorelease];

    [self setRepeatEnabled:_repeatEnabled];
    [self setKeepRatioEnabled:_keepRatioEnabled];
    [self setUserInteractionEnabled:_userInteractionEnabled];
    [self showPlaybackControls:_showPlaybackControls];

    // A clone can receive its source before being added to a running scene.
    [self setVisible:_videoPlayer->isRunning() && _videoPlayer->isVisible()];
    if (auto* view = cc::Director::getInstance()->getRenderView())
        [(CCRenderView*)view->getNativeView() addSubview:self.playerController.view];
    [self registerPlayerEventListener];

    // A STOPPED callback can change the source again. Finish installing this
    // player first and leave the callback's choice untouched on return.
    if (stopped && _videoPlayer)
        _videoPlayer->onPlayEvent((int)VideoPlayer::EventType::STOPPED);
}

- (void)videoFinished:(NSNotification*)notification
{
    if (![NSThread isMainThread])
    {
        dispatch_async(dispatch_get_main_queue(), ^{ [self videoFinished:notification]; });
        return;
    }
    AVPlayerItem* item = notification.object;
    if (!_videoPlayer || item != self.playerController.player.currentItem || _state != PlayerbackStatePlaying)
        return;

    [self retain];
    _state = PlayerbackStateCompleted;
    const bool running = _videoPlayer->isRunning();
    _videoPlayer->onPlayEvent((int)VideoPlayer::EventType::COMPLETED);
    // The callback can stop or detach the widget, destroy it or replace the item.
    if (_videoPlayer && _repeatEnabled && _state == PlayerbackStateCompleted &&
        item == self.playerController.player.currentItem && (!running || _videoPlayer->isRunning()))
    {
        [self seekTo:0];
        [self play];
    }
    [self release];
}

- (void)videoFailed:(AVPlayerItem*)item
{
    if (!_videoPlayer || item != self.playerController.player.currentItem ||
        _state == PlayerbackStateFailed || _state == PlayerbackStopped)
        return;
    [self.playerController.player pause];
    _state = PlayerbackStateFailed;
    _videoPlayer->onPlayEvent((int)VideoPlayer::EventType::ERROR);
}

- (void)failedToPlayToEnd:(NSNotification*)notification
{
    dispatch_async(dispatch_get_main_queue(), ^{ [self videoFailed:notification.object]; });
}

- (void)observeValueForKeyPath:(NSString*)keyPath ofObject:(id)object
                        change:(NSDictionary*)change context:(void*)context
{
    if (context != &itemStatusContext)
    {
        [super observeValueForKeyPath:keyPath ofObject:object change:change context:context];
        return;
    }
    // Unsupported assets fail before playback and send no end notification.
    // Never enter Lua from a KVO delivery or from a media worker thread.
    if ([(AVPlayerItem*)object status] == AVPlayerItemStatusFailed)
        dispatch_async(dispatch_get_main_queue(), ^{ [self videoFailed:object]; });
}

- (void)seekTo:(float)sec
{
    if (self.playerController.player)
        [self.playerController.player seekToTime:CMTimeMakeWithSeconds(sec, seekTimescale)
                                 toleranceBefore:kCMTimeZero toleranceAfter:kCMTimeZero];
}

- (void)setVisible:(BOOL)visible
{
    [self.playerController.view setHidden:!visible];
}

- (void)setKeepRatioEnabled:(BOOL)enabled
{
    _keepRatioEnabled = enabled;
    if (_keepRatioEnabled)
        self.playerController.videoGravity = AVLayerVideoGravityResizeAspect;
    else
        self.playerController.videoGravity = AVLayerVideoGravityResizeAspectFill;
}

- (void)play
{
    if (!_videoPlayer || _state == PlayerbackStateFailed) return;
    if (!self.playerController.player || self.playerController.player.currentItem.status == AVPlayerItemStatusFailed)
    {
        [self videoFailed:self.playerController.player.currentItem];
        return;
    }
    if (_state != PlayerbackStatePlaying)
    {
        [self.playerController.player play];
        _state = PlayerbackStatePlaying;
        _videoPlayer->onPlayEvent((int)VideoPlayer::EventType::PLAYING);
    }
}

- (void)pause
{
    if (self.playerController.player && _state == PlayerbackStatePlaying)
    {
        [self.playerController.player pause];
        _state = PlayerbackStatePaused;
        _videoPlayer->onPlayEvent((int)VideoPlayer::EventType::PAUSED);
    }
}

- (void)resume
{
    if (self.playerController.player && _state == PlayerbackStatePaused)
        [self play];
}

- (void)stop
{
    // AVPlayer doesn't have stop, so just pause it, and seek time to 0.
    if (self.playerController.player && _state != PlayerbackStopped)
    {
        [self seekTo:0];
        [self.playerController.player pause];
        _state = PlayerbackStopped;

        if (_videoPlayer)
            _videoPlayer->onPlayEvent((int)VideoPlayer::EventType::STOPPED);
    }
}

- (void)willResignActive:(NSNotification*)notification
{
    // Suspend the native player without turning an OS interruption into a
    // script pause. Respect pauses made in the AVKit controls as well.
    AVPlayer* player = self.playerController.player;
    _resumeWhenActive = _state == PlayerbackStatePlaying && player.rate != 0;
    if (_resumeWhenActive) [player pause];
}

- (void)didBecomeActive:(NSNotification*)notification
{
    if (!_resumeWhenActive) return;
    _resumeWhenActive = NO;
    if (_videoPlayer && _state == PlayerbackStatePlaying)
        [self.playerController.player play];
}

- (void)registerPlayerEventListener
{
    AVPlayerItem* item = self.playerController.player.currentItem;
    if (!item) return;
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(willResignActive:)
        name:UIApplicationWillResignActiveNotification object:nil];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(didBecomeActive:)
        name:UIApplicationDidBecomeActiveNotification object:nil];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(videoFinished:)
        name:AVPlayerItemDidPlayToEndTimeNotification object:item];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(failedToPlayToEnd:)
        name:AVPlayerItemFailedToPlayToEndTimeNotification object:item];
    [item addObserver:self forKeyPath:@"status"
              options:NSKeyValueObservingOptionInitial | NSKeyValueObservingOptionNew context:&itemStatusContext];
}

- (void)removePlayerEventListener
{
    AVPlayerItem* item = self.playerController.player.currentItem;
    if (!item) return;
    [[NSNotificationCenter defaultCenter] removeObserver:self name:UIApplicationWillResignActiveNotification object:nil];
    [[NSNotificationCenter defaultCenter] removeObserver:self name:UIApplicationDidBecomeActiveNotification object:nil];
    [[NSNotificationCenter defaultCenter] removeObserver:self name:AVPlayerItemDidPlayToEndTimeNotification object:item];
    [[NSNotificationCenter defaultCenter] removeObserver:self name:AVPlayerItemFailedToPlayToEndTimeNotification object:item];
    [item removeObserver:self forKeyPath:@"status" context:&itemStatusContext];
}

@end
//------------------------------------------------------------------------------------------------------------

VideoPlayer::VideoPlayer()
{
    _videoContext = [[UIVideoViewWrapperIos alloc] init:this];

    #if CC_VIDEOPLAYER_DEBUG_DRAW
    auto debugDrawNode = cc::DrawNode::create();
    _debugDrawNode = debugDrawNode.get();
    addChild(_debugDrawNode);
    #endif
}

bool VideoPlayer::init()
{
    return _videoContext && Widget::init();
}

VideoPlayer::~VideoPlayer()
{
    if (_videoContext)
    {
        [((UIVideoViewWrapperIos*)_videoContext) invalidate];
        [((UIVideoViewWrapperIos*)_videoContext) release];
        _videoContext = nullptr;
    }
}

void VideoPlayer::setFileName(std::string_view fileName)
{
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    // Preserve a missing file request for play() and clone(), but only pass
    // a resolved path to AVPlayer. An explicit empty source still clears it.
    auto resolved = FileUtils::getInstance()->fullPathForFilename(fileName);
    _videoURL    = resolved.empty() ? std::string(fileName) : resolved;
    _videoSource = VideoPlayer::Source::FILENAME;
    [((UIVideoViewWrapperIos*)_videoContext) setURL:(int) _videoSource:resolved];
}

void VideoPlayer::setURL(std::string_view videoUrl)
{
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    _videoURL    = videoUrl;
    _videoSource = VideoPlayer::Source::URL;
    [((UIVideoViewWrapperIos*)_videoContext) setURL:(int) _videoSource:_videoURL];
}

void VideoPlayer::setLooping(bool looping)
{
    _isLooping = looping;
    [((UIVideoViewWrapperIos*)_videoContext) setRepeatEnabled:_isLooping];
}

void VideoPlayer::setUserInputEnabled(bool enableInput)
{
    _isUserInputEnabled = enableInput;
    [((UIVideoViewWrapperIos*)_videoContext) setUserInteractionEnabled:enableInput];
}

void VideoPlayer::setStyle(StyleType style)
{
    _styleType = style;

    switch (style)
    {
    case StyleType::DEFAULT:
        [((UIVideoViewWrapperIos*)_videoContext) showPlaybackControls:TRUE];
        break;

    case StyleType::NONE:
        [((UIVideoViewWrapperIos*)_videoContext) showPlaybackControls:FALSE];
        break;
    }
}

void VideoPlayer::setPlayRate(float fRate) {}

void VideoPlayer::draw(Renderer* renderer, const Mat4& transform, uint32_t flags)
{
    cc::ui::Widget::draw(renderer, transform, flags);

    if (flags & FLAGS_TRANSFORM_DIRTY)
    {
        auto directorInstance = Director::getInstance();
        auto renderView           = directorInstance->getRenderView();
        auto frameSize        = renderView->getFrameSize();
        auto scaleFactor      = [static_cast<CCRenderView*>(renderView->getNativeView()) contentScaleFactor];

        auto winSize = directorInstance->getWinSize();

        auto leftBottom = convertToWorldSpace(Vec2::ZERO);
        auto rightTop   = convertToWorldSpace(Vec2(_contentSize.width, _contentSize.height));

        auto uiLeft = (frameSize.width / 2 + (leftBottom.x - winSize.width / 2) * renderView->getScaleX()) / scaleFactor;
        auto uiTop  = (frameSize.height / 2 - (rightTop.y - winSize.height / 2) * renderView->getScaleY()) / scaleFactor;

        [((UIVideoViewWrapperIos*)_videoContext) setFrame:
                                                   uiLeft:uiTop:(rightTop.x - leftBottom.x) * renderView->getScaleX() /
                                              scaleFactor:((rightTop.y - leftBottom.y) * renderView->getScaleY() /
                                                           scaleFactor)];
    }

    #if CC_VIDEOPLAYER_DEBUG_DRAW
    _debugDrawNode->clear();
    auto size         = getContentSize();
    Point vertices[4] = {Point::ZERO, Point(size.width, 0), Point(size.width, size.height), Point(0, size.height)};
    _debugDrawNode->drawPoly(vertices, 4, true, Color4F(1.0, 1.0, 1.0, 1.0));
    #endif
}

bool VideoPlayer::isFullScreenEnabled() const
{
    return [((UIVideoViewWrapperIos*)_videoContext) isFullScreenEnabled];
}

void VideoPlayer::setFullScreenEnabled(bool enabled)
{
    [((UIVideoViewWrapperIos*)_videoContext) setFullScreenEnabled:enabled];
}

void VideoPlayer::setKeepAspectRatioEnabled(bool enable)
{
    if (_keepAspectRatioEnabled != enable)
    {
        _keepAspectRatioEnabled = enable;
        [((UIVideoViewWrapperIos*)_videoContext) setKeepRatioEnabled:enable];
    }
}

void VideoPlayer::play()
{
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    if (!_videoURL.empty())
    {
        [((UIVideoViewWrapperIos*)_videoContext) play];
    }
}

void VideoPlayer::pause()
{
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    if (!_videoURL.empty())
    {
        [((UIVideoViewWrapperIos*)_videoContext) pause];
    }
}

void VideoPlayer::resume()
{
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    if (!_videoURL.empty())
    {
        [((UIVideoViewWrapperIos*)_videoContext) resume];
    }
}

void VideoPlayer::stop()
{
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    if (!_videoURL.empty())
    {
        [((UIVideoViewWrapperIos*)_videoContext) stop];
    }
}

void VideoPlayer::seekTo(float sec)
{
    if (!std::isfinite(sec) || sec < 0 ||
        static_cast<double>(sec) >= static_cast<double>(std::numeric_limits<int64_t>::max()) / seekTimescale) return;
    if (!_videoURL.empty())
    {
        [((UIVideoViewWrapperIos*)_videoContext) seekTo:sec];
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

    if (!visible)
    {
        [((UIVideoViewWrapperIos*)_videoContext) setVisible:NO];
    }
    else if (isRunning())
    {
        [((UIVideoViewWrapperIos*)_videoContext) setVisible:YES];
    }
}

void VideoPlayer::onEnter()
{
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    Widget::onEnter();
    if (isVisible())
    {
        [((UIVideoViewWrapperIos*)_videoContext) setVisible:YES];
    }
}

void VideoPlayer::onExit()
{
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    Widget::onExit();
    [((UIVideoViewWrapperIos*)_videoContext) setVisible:NO];
}

void VideoPlayer::addEventListener(const VideoPlayer::ccVideoPlayerCallback& callback)
{
    _eventCallback = callback;
}

void VideoPlayer::onPlayEvent(int event)
{
    if (event < static_cast<int>(EventType::PLAYING) || event > static_cast<int>(EventType::ERROR)) return;
    cc::IntrusivePtr<VideoPlayer> keepAlive(this);
    _isPlaying = event == static_cast<int>(EventType::PLAYING);
    const auto callback = _eventCallback;
    if (callback) callback(this, static_cast<EventType>(event));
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
    addEventListener(model->_eventCallback);
}

#endif
