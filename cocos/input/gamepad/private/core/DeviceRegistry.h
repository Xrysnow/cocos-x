#pragma once

#include "../GamepadBackend.h"
#include "../mapping/BindingPlan.h"
#include "../mapping/MappingDatabase.h"
#include "FrameData.h"

#include <map>
#include <set>

namespace cc::input::detail {

struct Endpoint {
    EndpointDescriptor descriptor;
    std::uint64_t cursor;
    bool awaitingBaseline = false;
    bool focusBaseline = false;
};

struct SensorStream {
    std::multiset<unsigned> depths;
    // Indices into the pending frame. Several queue drains may precede one publication.
    std::vector<std::size_t> slots;
    std::size_t limit = 0;
    std::size_t oldest = 0;
    std::optional<std::size_t> gap;
};

struct Device {
    PadState view;
    EndpointKey primary;
    std::map<EndpointKey, Endpoint> endpoints;
    RawState raw;
    MappingSelection mapping;
    std::shared_ptr<const MappingSelection> local;
    std::shared_ptr<const MappingSelection> requestedLocal;
    std::optional<unsigned> reservedPlayer;
    std::optional<EndpointKey> hapticOwner;
    std::bitset<ButtonCount> suppressedButtons;
    LogicalState logical;
    unsigned rawWatchers = 0;
    std::array<SensorStream, SensorCount> sensors;
};

class DeviceRegistry {
public:
    Device* find(DeviceId);
    const Device* find(DeviceId) const;
    Device* find(EndpointKey);
    Device* associated(EndpointKey, const EndpointDescriptor&);
    bool acceptGeneration(EndpointKey);
    std::optional<EndpointKey> previousGeneration(EndpointKey) const;
    Device* create(EndpointKey, EndpointDescriptor, RawBaseline);
    void addEndpoint(Device&, EndpointKey, EndpointDescriptor, std::uint64_t);
    void removeEndpoint(Device&, EndpointKey);
    void replacePrimary(Device&, EndpointKey, EndpointDescriptor, RawBaseline);
    void erase(DeviceId);
    void refreshCapabilities(Device&);
    std::optional<EndpointKey> owner(const Device&, Feature) const;
    std::optional<EndpointKey> owner(const Device&, Sensor) const;
    Error canReservePlayer(DeviceId, std::optional<unsigned>) const;
    std::map<DeviceId, Device>& devices() { return _devices; }

    static bool validBaseline(const RawLayout&, const RawState&);

private:
    void setPrimary(Device&, EndpointKey, RawBaseline);

    std::map<DeviceId, Device> _devices;
    std::map<EndpointKey, DeviceId> _routes;
    std::map<std::pair<std::uint64_t, std::uint64_t>, std::uint64_t> _generations;
};

} // namespace cc::input::detail
