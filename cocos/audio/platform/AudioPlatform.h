#pragma once
#include "platform/PlatformMacros.h"
#include "platform/PlatformConfig.h"
#include <chrono>
#include <string>

NS_CC_BEGIN
namespace AudioInternal
{
    // Monotonic media time excluding app and audio-session suspension.
    std::chrono::steady_clock::time_point playbackTime();

#if CC_TARGET_PLATFORM == CC_PLATFORM_IOS
    bool initializeAudioSession(std::string& error);
    void shutdownAudioSession();
#else
    inline bool initializeAudioSession(std::string&) { return true; }
    inline void shutdownAudioSession() {}
#endif
}
NS_CC_END
