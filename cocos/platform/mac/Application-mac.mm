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
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#include <algorithm>
#include <cerrno>
#include <mach/mach_time.h>
#include <sys/event.h>
#include <unistd.h>
#include <thread>

#include "platform/Application.h"
#include "platform/desktop/RenderViewImpl-desktop.h"
#include "platform/FileUtils.h"
#include "math/Math.h"
#include "base/Director.h"
#include "base/ccUtils.h"

NS_CC_BEGIN

namespace
{
class FrameTimer
{
public:
    FrameTimer() { mach_timebase_info(&_timebase); }
    ~FrameTimer()
    {
        if (_queue >= 0)
            close(_queue);
    }

    void finish(uint64_t start, std::chrono::nanoseconds interval, bool visible)
    {
        // Preserve the existing yield-only range for uncapped workloads.
        if (interval <= std::chrono::milliseconds(1))
        {
            _deadline = 0;
            std::this_thread::yield();
            return;
        }

        // Accumulate deadlines, not wake-up delays. Rebase on a rate change,
        // a hidden surface or a late wake-up instead of issuing catch-up frames.
        const auto ticks = uint64_t(__uint128_t(interval.count()) * _timebase.denom / _timebase.numer);
        if (!_deadline || !visible || interval != _interval || start > _deadline + ticks / 4)
            _deadline = start;
        _interval = interval;
        _deadline += ticks;
        if (mach_absolute_time() >= _deadline)
        {
            _deadline = 0;
            std::this_thread::yield();
            return;
        }

        if (visible && _queue >= 0)
        {
            struct kevent change, event;
            EV_SET(&change, 1, EVFILT_TIMER, EV_ADD | EV_ONESHOT,
                   NOTE_ABSOLUTE | NOTE_MACHTIME | NOTE_CRITICAL, _deadline, nullptr);
            int result;
            do
            {
                result = kevent(_queue, &change, 1, &event, 1, nullptr);
            } while (result < 0 && errno == EINTR);
            if (result == 1 && !(event.flags & EV_ERROR))
                return;

            // A failed timer must not remove the frame limit.
            close(_queue);
            _queue = -1;
        }
        while (mach_wait_until(_deadline) == KERN_ABORTED) {}
        _deadline = 0;
    }

private:
    int _queue = kqueue();
    mach_timebase_info_data_t _timebase{};
    uint64_t _deadline = 0;
    std::chrono::nanoseconds _interval{};
};
} // namespace

Application* Application::sm_pSharedApplication = nullptr;

Application::Application() : _animationInterval(16666667)
{
    CCASSERT(!sm_pSharedApplication, "sm_pSharedApplication already exist");
    sm_pSharedApplication = this;
}

Application::~Application()
{
    CCASSERT(this == sm_pSharedApplication, "sm_pSharedApplication != this");
    sm_pSharedApplication = 0;
}

int Application::run()
{
    initRenderViewAttributes();
    if (!applicationDidFinishLaunching())
    {
        return 1;
    }

    FrameTimer timer;
    auto director = Director::getInstance();
    auto renderView   = director->getRenderView();

    // Retain renderView to avoid renderView being released in the while loop
    renderView->retain();
    auto* desktopView = static_cast<RenderViewImpl*>(renderView);

    while (!renderView->windowShouldClose())
    {
        const auto start = mach_absolute_time();
        director->mainLoop();
        renderView->pollEvents();
        if (!renderView->windowShouldClose())
            timer.finish(start, _animationInterval, desktopView->isRenderSurfaceAvailable());
    }

    /* Only work on Desktop
     *  Director::mainLoop is really one frame logic
     *  when we want to close the window, we should call Director::end();
     *  then call Director::mainLoop to do release of internal resources
     */
    if (renderView->isRenderReady())
    {
        director->end();
        director->mainLoop();
    }

    renderView->release();

    return 0;
}

void Application::setAnimationInterval(float interval)
{
    _animationInterval =
        std::chrono::nanoseconds{static_cast<std::chrono::nanoseconds::rep>(std::nano::den * interval)};
}

Application::Platform Application::getTargetPlatform()
{
    return Platform::macOS;
}

std::string Application::getVersion()
{
    NSString* version = [[[NSBundle mainBundle] infoDictionary] objectForKey:@"CFBundleShortVersionString"];
    if (version)
    {
        return [version UTF8String];
    }
    return "";
}

/////////////////////////////////////////////////////////////////////////////////////////////////
// static member function
//////////////////////////////////////////////////////////////////////////////////////////////////

Application* Application::getInstance()
{
    CCASSERT(sm_pSharedApplication, "sm_pSharedApplication not set");
    return sm_pSharedApplication;
}

const char* Application::getCurrentLanguageCode()
{
    static char code[3]       = {0};
    NSUserDefaults* defaults  = [NSUserDefaults standardUserDefaults];
    NSArray* languages        = [defaults objectForKey:@"AppleLanguages"];
    NSString* currentLanguage = [languages objectAtIndex:0];

    // get the current language code.(such as English is "en", Chinese is "zh" and so on)
    NSDictionary* temp     = [NSLocale componentsFromLocaleIdentifier:currentLanguage];
    NSString* languageCode = [temp objectForKey:NSLocaleLanguageCode];
    [languageCode getCString:code maxLength:3 encoding:NSASCIIStringEncoding];
    code[2] = '\0';
    return code;
}

LanguageType Application::getCurrentLanguage()
{
    // get the current language and country config
    NSUserDefaults* defaults  = [NSUserDefaults standardUserDefaults];
    NSArray* languages        = [defaults objectForKey:@"AppleLanguages"];
    NSString* currentLanguage = [languages objectAtIndex:0];

    // get the current language code.(such as English is "en", Chinese is "zh" and so on)
    NSDictionary* temp     = [NSLocale componentsFromLocaleIdentifier:currentLanguage];
    NSString* languageCode = [temp objectForKey:NSLocaleLanguageCode];

    return utils::getLanguageTypeByISO2([languageCode UTF8String]);
}

bool Application::openURL(std::string_view url)
{
    NSString* msg = [NSString stringWithCString:url.data() encoding:NSUTF8StringEncoding];
    NSURL* nsUrl  = [NSURL URLWithString:msg];
    return [[NSWorkspace sharedWorkspace] openURL:nsUrl];
}

void Application::setStartupScriptFilename(std::string_view startupScriptFile)
{
    _startupScriptFilename = startupScriptFile;
    std::replace(_startupScriptFilename.begin(), _startupScriptFilename.end(), '\\', '/');
}

std::string_view Application::getStartupScriptFilename()
{
    return _startupScriptFilename;
}

NS_CC_END
