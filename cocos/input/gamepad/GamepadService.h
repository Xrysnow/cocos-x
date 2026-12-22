#pragma once

#include "input/gamepad/GamepadFrame.h"
#include "input/gamepad/GamepadMapping.h"

#include <functional>
#include <memory>
#include <utility>

namespace cc {
class Director;
namespace haptics { class HapticService; }
}

namespace cc::input {

namespace detail {
class GamepadBackend;
}

/** Move-only lease for raw events or sensor samples. Close or destroy it on the engine thread, even after disconnect. */
class Subscription {
public:
    Subscription(Subscription&& other) noexcept : _onClose(std::exchange(other._onClose, {})) {}

    Subscription& operator=(Subscription&& other) noexcept {
        if (this != &other) {
            close();
            _onClose = std::exchange(other._onClose, {});
        }
        return *this;
    }

    ~Subscription() { close(); }

    /** Release this subscription. Repeated calls are harmless. */
    void close() noexcept {
        if (auto callback = std::exchange(_onClose, {})) {
            callback();
        }
    }

private:
    friend class GamepadService;

    explicit Subscription(std::function<void()> onClose) : _onClose(std::move(onClose)) {}

    std::function<void()> _onClose;
};

/** Director-owned controller service. Query input and submit feedback on the engine thread. */
class CC_DLL GamepadService {
public:
    GamepadService();
    ~GamepadService();

    GamepadService(const GamepadService&) = delete;
    GamepadService& operator=(const GamepadService&) = delete;

    /** Borrow the latest published input frame. Obtain a fresh view after each update. */
    Frame frame() const noexcept;
    /** Access the Body service shared by legacy and preset output.
     * @return Borrowed service, valid for this GamepadService's lifetime.
     */
    haptics::HapticService& getHaptics() const;
    /** Return a weak token that expires when the service is destroyed. */
    std::weak_ptr<const void> lifetimeToken() const noexcept;
    /** Apply SDL-style binding fields to this connection. Pass the current inputLayout() so stale raw indices are rejected.
     * Prefix fields with "inherit:1," to keep unedited outputs of the default mapping at installation time.
     * Empty fields remove the local mapping. */
    MappingResult setLocalBindings(DeviceId id, std::string_view layoutId,
                                   std::string_view bindingFields);
    /** Import one SDL-format mapping line at the specified source priority. Inspect change and diagnostics. */
    MappingResult addGamepadMapping(std::string_view line,
                                    MappingSource source = MappingSource::Application);
    /** Import UTF-8 mapping lines and return per-outcome counts and line diagnostics. */
    ImportReport importMappings(std::string_view utf8,
                                MappingSource source = MappingSource::Application);
    /** Read the selected mapping for this connection. Returns NoMapping when no mapping is active. */
    Result<std::string> mappingFor(DeviceId id) const;
    /** Reserve a logical player slot for this connection. An empty slot removes the assignment. */
    Error assignPlayer(DeviceId id, std::optional<unsigned> slot);
    /** Release this controller's logical player slot. */
    Error clearPlayer(DeviceId id);
    /** Subscribe to samples of the given sensor. Keep the lease while reading motion events.
     * @param depth Samples per published frame, from 1 to 4096. The largest active depth for
     * this device and sensor wins. Older samples are replaced by one SensorOverflow gap.
     */
    Result<Subscription> subscribeSensor(DeviceId id, Sensor type, unsigned depth);
    /** Subscribe to raw button, axis and hat change events until the lease closes. */
    Result<Subscription> watchRaw(DeviceId id);
    /** Queue a feedback command. Match the returned ID to an OutputDone event for the final outcome. */
    Result<CommandId> submit(DeviceId id, const OutputCommand& command);
    /** Queue body rumble and observe its outcome in an OutputDone event.
     * @param low Low-frequency motor strength from 0 to 1.
     * @param high High-frequency motor strength from 0 to 1.
     * @param durationMs Duration from 0 to 60000 milliseconds. Zero stops the motors.
     * @return The accepted command ID or a submission error.
     */
    Result<CommandId> rumble(DeviceId id, float low, float high, unsigned durationMs);
    /** Queue independent left and right trigger motor strengths from 0 to 1 for durationMs milliseconds. */
    Result<CommandId> triggerRumble(DeviceId id, float left, float right, unsigned durationMs);
    /** Set the controller's RGB light using three 8-bit color components. */
    Result<CommandId> rgb(DeviceId id, std::uint8_t r, std::uint8_t g, std::uint8_t b);
    /** Set the supported player indicator bits. Query the pad's playerLightMask() for the available bits. */
    Result<CommandId> playerLights(DeviceId id, unsigned mask);
    /** Configure one adaptive trigger. Start and strength range from 0 to 1. For vibration, use a frequency within the reported trigger limits. */
    Result<CommandId> adaptiveTrigger(DeviceId id, Side side, TriggerMode mode, float start, float strength, float hz);
    /** Stop feedback on the selected channel. The default selects every channel. */
    Result<CommandId> stop(DeviceId id, Channel channel = Channel::All);
    /** Create a grip waveform handle from a static or independently reopenable audio source. Call play() to claim the body channel. */
    Result<HapticPlayback> createHapticPlayback(DeviceId id, AudioSource& source);

private:
    friend class ::cc::Director;
    friend class GamepadTestAccess;

    enum class StartMode { Immediate, FirstFrame };
    GamepadService(std::unique_ptr<detail::GamepadBackend> backend, std::size_t reportCapacity,
                   std::size_t controlCapacity, StartMode startMode = StartMode::Immediate);
    void maintain(bool paused);
    void publish();
    void setFocused(bool focused);
    void resetHapticScopes();

    class Impl;
    std::unique_ptr<Impl> _impl;
};

} // namespace cc::input
