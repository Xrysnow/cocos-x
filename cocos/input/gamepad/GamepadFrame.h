#pragma once

#include "input/gamepad/GamepadOutput.h"

#include <cstddef>
#include <memory>
#include <string_view>
#include <utility>

namespace cc::input {

/** Borrowed button states, hat masks and signed axis readings in device-native order. */
struct RawView {
    std::span<const std::uint8_t> buttons;
    std::span<const std::uint8_t> hats;
    std::span<const std::int16_t> axes;
};

/** Discriminator for the event payload. */
enum class EventKind { Device, Button, Axis, Raw, Contact, Motion, Power, InputGap, OutputDone };
/** Device, mapping, focus or assignment change reported in a frame. */
enum class Change {
    Connected, Disconnected, MappingChanged, CapabilitiesChanged, BaselineReady,
    FocusLost, FocusGained, PlayerChanged
};
/** Type of the zero-based control index in a raw change. */
enum class RawKind { Button, Axis, Hat };
/** Logical button and its new pressed state. */
struct ButtonEdge { Button button; bool down; };
/** Logical axis and its new signed integer value. */
struct AxisChange { Axis axis; std::int16_t value; };
/** Unmapped control change identified by kind and zero-based index. */
struct RawChange { RawKind kind; unsigned index; int value; };
/** Device or mapping transition with the associated revision. */
struct DeviceChange { Change kind; std::uint32_t revision; };
/** Reason input samples or reports could not be delivered continuously. */
enum class GapCause { QueueOverflow, DriverOverflow, SensorOverflow, ClockReset };
/** Discontinuity with an optional count of lost reports or samples. */
struct InputGap {
    GapCause cause;
    std::optional<unsigned> lostCount;
    std::optional<Sensor> sensor{}; ///< Only the indicated stream lost samples on SensorOverflow.
};

/** Type-specific data for the event's EventKind. */
using Payload = std::variant<DeviceChange, ButtonEdge, AxisChange, RawChange,
                             Contact, Motion, Power, InputGap, OutputDone>;

/** An owned event with a one-based order and a signed microsecond offset from the frame cutoff. */
struct GamepadEvent {
    DeviceId device{};
    std::uint64_t reportSeq = 0;
    std::uint64_t receivedNs = 0;
    std::uint32_t subIndex = 0; ///< Position within a report that produced multiple events.
    std::optional<std::uint64_t> sourceNs; ///< Source timestamp, when the backend can provide one.
    TimeQuality timeQuality = TimeQuality::ReceiveOnly;
    Reason reason = Reason::Physical;
    Payload payload;
    EventKind kind = EventKind::Device;
    std::size_t order = 0;
    double offsetUs = 0; ///< Signed difference from cutoffNs(), in microseconds.
};

namespace detail {
struct PadState;
struct FrameData;

struct FrameStamp {
    bool current() const noexcept {
        const auto live = epoch.lock();
        return live && *live == tick;
    }

    std::weak_ptr<const std::uint64_t> epoch;
    std::uint64_t tick;
};
} // namespace detail

/** Borrowed controller state. Queries return StaleFrame after the next publication or service destruction. Borrowed results expire with the view. */
class CC_DLL Pad {
public:
    /** Borrow device identity and mapping metadata for this frame. */
    Result<const DeviceInfo*> info() const noexcept;
    /** Check whether logical bindings are available. */
    Result<bool> mapped() const noexcept;
    /** Read the layout identifier required by setLocalBindings(). */
    Result<std::string_view> inputLayout() const noexcept;
    /** Read the current mapping status string. */
    Result<std::string_view> mappingStatus() const noexcept;
    /** Read the revision of this controller's mapping. */
    Result<std::uint32_t> mappingRevision() const noexcept;
    /** Read the held state at the frame cutoff. */
    Result<bool> down(Button button) const noexcept;
    /** Check for a press edge in this frame. A short tap can also have a release edge. */
    Result<bool> pressed(Button button) const noexcept;
    /** Check for a release edge in this frame. */
    Result<bool> released(Button button) const noexcept;
    /** Read a mapped axis in integer units. An absent axis has no value. */
    Result<std::optional<std::int16_t>> axisValue(Axis axis) const noexcept;
    /** Read a normalized axis value. Sticks range from -1 to 1 and triggers from 0 to 1. */
    Result<std::optional<float>> axis(Axis axis) const noexcept;
    /** Return the button's display label, falling back to its positional name. */
    Result<std::string_view> label(Button button) const noexcept;
    /** Borrow raw controls in device layout order. */
    Result<RawView> raw() const noexcept;
    /** Borrow the touch contacts in this frame. */
    Result<std::span<const Contact>> contacts() const noexcept;
    /** Read the latest available sample for this sensor. */
    Result<std::optional<Motion>> latest(Sensor sensor) const noexcept;
    /** Read the reported battery or power supply state. Percentage and coarse level are optional. */
    Result<Power> power() const noexcept;
    /** Read the reported transport, which may be unknown. */
    Result<Link> link() const noexcept;
    /** Read the assigned logical player slot, if any. */
    Result<std::optional<unsigned>> player() const noexcept;
    /** Check whether the controller exposes this logical button. */
    Result<bool> hasButton(Button button) const noexcept;
    /** Check whether the controller exposes this logical axis. */
    Result<bool> hasAxis(Axis axis) const noexcept;
    /** Check whether the controller can supply this sensor. */
    Result<bool> hasSensor(Sensor sensor) const noexcept;
    /** Check whether this feedback or input feature is currently available. */
    Result<bool> hasFeature(Feature feature) const noexcept;
    /** Read the supported finger count for each touch surface. */
    Result<std::span<const unsigned>> fingersPerPad() const noexcept;
    /** Read the reported sample rate in hertz, when available. */
    Result<std::optional<float>> nominalHz(Sensor sensor) const noexcept;
    /** Read supported adaptive trigger modes and frequency limits for one side. */
    Result<std::optional<TriggerLimits>> triggerLimits(Side side) const noexcept;
    /** Read the bit mask of supported player lights. */
    Result<std::uint32_t> playerLightMask() const noexcept;

private:
    friend class Frame;
    friend class GamepadService;

    Pad(const detail::PadState* data, const detail::FrameStamp& stamp) noexcept : _data(data), _stamp(stamp) {}
    template<class Read> auto query(Read read) const noexcept;

    const detail::PadState* _data;
    detail::FrameStamp _stamp;
};

/** Independent iterator over events in a single published frame. */
class CC_DLL EventCursor {
public:
    /** Return the next owned event, an empty optional at end of frame, or StaleFrame if the frame has expired. */
    Result<std::optional<GamepadEvent>> next() noexcept;

private:
    friend class Frame;

    EventCursor(const detail::FrameData* data, const detail::FrameStamp& stamp) noexcept : _data(data), _stamp(stamp) {}

    const detail::FrameData* _data;
    detail::FrameStamp _stamp;
    std::size_t _index = 0;
};

/** Read-only view of one published logical update. */
class CC_DLL Frame {
public:
    using TimeResult = Result<std::uint64_t>;

    /** Read the logical update number. */
    TimeResult tick() const noexcept;
    /** Read the frame cutoff on the monotonic clock, in nanoseconds. */
    TimeResult cutoffNs() const noexcept;
    /** List the controller connection IDs visible in this frame. */
    Result<std::span<const DeviceId>> devices() const noexcept;
    /** Look up one connection. An empty optional means it is absent from this frame. */
    Result<std::optional<Pad>> find(DeviceId id) const noexcept;
    /** Create a cursor at the first event. Each cursor advances independently. */
    Result<EventCursor> events() const noexcept;

private:
    friend class detail::FrameBuilder;

    Frame(const detail::FrameData* data, detail::FrameStamp stamp) noexcept : _data(data), _stamp(std::move(stamp)) {}

    const detail::FrameData* _data;
    detail::FrameStamp _stamp;
};

} // namespace cc::input
