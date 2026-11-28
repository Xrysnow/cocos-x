#pragma once

#include "input/gamepad/GamepadTypes.h"
#include "audio/AudioDirectPlayback.h"

#include <chrono>
#include <memory>
#include <variant>

namespace cc { class AudioSource; }

namespace cc::input {

namespace detail { class OutputRouter; }

/** Low/high body motor strengths in [0, 1] and their duration in milliseconds. */
struct Rumble {
    float low = 0;
    float high = 0;
    std::chrono::milliseconds duration{};
};

/** Cause of grip waveform interruption or retirement. */
enum class HapticStopReason { None, Requested, Replaced, FocusLost, EndpointLost, Disconnected };

/** Current grip playback state, source position in seconds and output settings. */
struct HapticPlaybackSnapshot {
    AudioPlaybackState state = AudioPlaybackState::Closed;
    Error error = Error::None;
    double positionSeconds = 0;
    std::optional<double> durationSeconds;
    float intensity = 1;
    bool looping = false;
    bool seekable = false;
    HapticStopReason stopReason = HapticStopReason::None;
};

/** Owning grip waveform handle. Call its methods and release it on the engine thread. */
class CC_DLL HapticPlayback {
public:
    HapticPlayback(HapticPlayback&&) noexcept;
    HapticPlayback& operator=(HapticPlayback&&) noexcept;
    ~HapticPlayback();

    /** Start waveform output and claim the body channel. */
    Error play();
    /** Pause at the current source position while retaining the grip channel. */
    Error pause();
    /** Continue a paused waveform. */
    Error resume();
    /** Stop waveform playback and release its grip ownership. */
    Error stop();
    /** Seek to the specified source time in seconds when the source supports seeking. */
    Error seekTime(double seconds);
    /** Enable or disable looping for this waveform. */
    Error setLooping(bool enabled);
    /** Set waveform strength from 0 to 1. The default is 1. */
    Error setIntensity(float intensity);
    /** Read playback state, source timing, intensity and the last stop reason. */
    HapticPlaybackSnapshot snapshot() const;
    /** Release this handle and its playback resources. Repeated calls are harmless. */
    void close() noexcept;

private:
    friend class detail::OutputRouter;
    struct Session;
    explicit HapticPlayback(std::shared_ptr<Session> session);
    std::shared_ptr<Session> _session;
};

/** Independent left and right trigger motor strengths in [0, 1] for a finite duration. */
struct TriggerRumble {
    float left = 0;
    float right = 0;
    std::chrono::milliseconds duration{};
};

/** Eight-bit red, green and blue controller light values. */
struct Rgb {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
};

/** Bit mask for the controller's player indicators. */
struct PlayerLights { std::uint32_t mask = 0; };

/** Disable an adaptive trigger or apply resistance or vibration. */
enum class TriggerMode { Off, Resistance, Vibration };
/** Effect on one trigger with normalized start and strength and a vibration frequency in hertz. */
struct AdaptiveTrigger {
    Side side = Side::Left;
    TriggerMode mode = TriggerMode::Off;
    float start = 0;
    float strength = 0;
    float hz = 0;
};

/** Feedback output affected by a stop command. */
enum class Channel { All, Body, Triggers, AdaptiveLeft, AdaptiveRight, Lights };
/** Request to stop one feedback channel or all channels. */
struct Stop { Channel channel = Channel::All; };

/** Feedback payload accepted by GamepadService::submit(). */
using OutputCommand = std::variant<Rumble, TriggerRumble, Rgb, PlayerLights, AdaptiveTrigger, Stop>;

/** Final disposition of an accepted feedback command. */
enum class Completion {
    Applied,    ///< The backend applied the command.
    Superseded, ///< A newer command replaced this one.
    Cancelled,  ///< The command was withdrawn before completion.
    Failed      ///< The command failed. Inspect OutputDone::error.
};
/** Asynchronous completion identifying the command, its disposition and any backend error. */
struct OutputDone {
    CommandId command{};
    Completion status = Completion::Failed;
    Error error = Error::None;
};

} // namespace cc::input
