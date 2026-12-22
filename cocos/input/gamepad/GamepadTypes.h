#pragma once

#include "platform/PlatformDefine.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace cc::input {

class CC_DLL GamepadService;
namespace detail {
class DeviceRegistry;
class FrameBuilder;
}

/** Opaque ID for one controller connection. */
enum class DeviceId : std::uint32_t {};
/** Feedback submission ID carried by its completion event. */
enum class CommandId : std::uint32_t {};

/** Logical button positions shared by controller layouts. Query label() for display text. */
enum class Button : std::uint8_t {
    South, East, West, North, Back, Guide, Start, LeftStick, RightStick,
    LeftShoulder, RightShoulder, DpadUp, DpadDown, DpadLeft, DpadRight,
    Misc1, RightPaddle1, LeftPaddle1, RightPaddle2, LeftPaddle2, TouchpadClick,
    Misc2, Misc3, Misc4, Misc5, Misc6
};

/** Logical stick and trigger axes after applying the controller mapping. */
enum class Axis { LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger };
/** Acceleration or angular velocity, for the whole controller or an individual grip. */
enum class Sensor { Accel, Gyro, AccelLeft, GyroLeft, AccelRight, GyroRight };
/** Left or right side of a controller. */
enum class Side { Left, Right };
/** Input or feedback capability advertised by the current route. */
enum class Feature {
    BodyRumble, TriggerRumble, MonoLed, RgbLed, PlayerLights, AdaptiveLeft, AdaptiveRight, BodyHaptics
};
/** Cause of a published transition, including synthetic focus and resynchronization changes. */
enum class Reason {
    Physical, Connect, Disconnect, FocusLost, FocusGained, Remap, Resync, Configuration, Command
};
/** Synchronous query or submission error. None means the operation succeeded. */
enum class Error {
    None, Unsupported, Disconnected, Busy, PermissionDenied, InvalidArgument,
    NoMapping, BackendFailure, QueueFull, StaleFrame
};
/** Source of an event timestamp, from host receipt to a calibrated device clock. */
enum class TimeQuality { ReceiveOnly, ConvertedOS, CalibratedDevice };
/** Controller family reported by the primary input endpoint. */
enum class GamepadType : std::uint8_t {
    Unknown, XboxCompatible, DualShock4, DualSense, DualSenseEdge,
    SwitchPro, JoyConLeft, JoyConRight, JoyConPair
};

inline constexpr unsigned ButtonCount = static_cast<unsigned>(Button::Misc6) + 1;
inline constexpr unsigned AxisCount = static_cast<unsigned>(Axis::RightTrigger) + 1;
inline constexpr unsigned SensorCount = static_cast<unsigned>(Sensor::GyroRight) + 1;
inline constexpr unsigned FeatureCount = static_cast<unsigned>(Feature::BodyHaptics) + 1;

/** A successful query value or an error. An optional value inside a successful result can itself be empty. */
template<class T>
struct Result {
    std::optional<T> value;
    Error error = Error::None;
    explicit operator bool() const noexcept { return value.has_value(); }
};

struct MappingDetails;

/** Identity, connection metadata and selected mapping for one pad. */
struct DeviceInfo {
    DeviceId id{};
    std::string name;
    std::string mappingGuid;
    std::string layout;
    std::string mappingName;
    std::optional<std::uint16_t> vendor;
    std::optional<std::uint16_t> product;
    std::optional<std::uint16_t> version;
    std::optional<std::string> serial;
    GamepadType controllerType = GamepadType::Unknown; // Reported by the primary input endpoint.
    std::shared_ptr<const MappingDetails> mapping; ///< Shared across frames until the mapping changes.
};

/** Adaptive trigger modes supported on one side, with the vibration frequency range in hertz. */
struct TriggerLimits {
    bool resistance = false;
    bool vibration = false;
    float minHz = 0;
    float maxHz = 0;
    bool operator==(const TriggerLimits&) const = default;
};

/** Controls, sensors and feedback currently advertised for a physical device. */
class CC_DLL Capabilities {
public:
    /** Check for a mapped logical button. */
    bool has(Button) const noexcept;
    /** Check for a mapped logical axis. */
    bool has(Axis) const noexcept;
    /** Check whether a motion sensor is available. */
    bool has(Sensor) const noexcept;
    /** Check the availability of a feedback or input feature. */
    bool has(Feature) const noexcept;
    /** Return the maximum simultaneous contacts per touch surface. */
    std::span<const unsigned> fingersPerPad() const noexcept;
    /** Read the nominal sensor sample rate, when known. */
    std::optional<float> nominalHz(Sensor) const noexcept;
    /** Read the adaptive trigger limits for one side, when available. */
    std::optional<TriggerLimits> triggerLimits(Side) const noexcept;
    /** Return the supported player-indicator bits. */
    std::uint32_t playerLightMask() const noexcept;

private:
    friend class detail::DeviceRegistry;
    friend class detail::FrameBuilder;
    friend class GamepadService;

    std::bitset<ButtonCount> _buttons;
    std::bitset<AxisCount> _axes;
    std::bitset<SensorCount> _sensors;
    std::bitset<FeatureCount> _features;
    std::vector<unsigned> _fingersPerPad;
    std::array<std::optional<float>, SensorCount> _nominalHz{};
    std::array<std::optional<TriggerLimits>, 2> _triggerLimits{};
    std::uint32_t _playerLightMask = 0;
};

/** Lifetime stage of one touch contact. */
enum class ContactPhase { Down, Move, Up, Cancel };
/** Touch position on a surface with normalized coordinates and optional pressure. */
struct Contact {
    unsigned pad = 0;
    unsigned finger = 0;
    ContactPhase phase = ContactPhase::Down;
    float x = 0;
    float y = 0;
    std::optional<float> pressure;
};

/** Three-component sensor sample with an optional device timestamp in nanoseconds. */
struct Motion {
    Sensor sensor = Sensor::Accel;
    std::array<float, 3> xyz{};
    std::optional<std::uint64_t> deviceTimeNs;
};

/** Power or charging state reported by the device. */
enum class PowerState { Unknown, OnBattery, Charging, Charged, External };
/** Battery status with optional percentage or coarse level from 0 to 3. */
struct Power {
    using State = PowerState;
    State state = State::Unknown;
    std::optional<unsigned> percent;
    std::optional<unsigned> level;  // 0..3 for devices that report a coarse level.
};

/** Connection transport reported by the backend. */
enum class Link { Unknown, Wired, Wireless };

} // namespace cc::input
