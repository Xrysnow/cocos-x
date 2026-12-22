#pragma once

#include "../GamepadBackend.h"

#include <algorithm>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <utility>

namespace cc::input::detail {

class MappingDatabase;
struct MappingSelection;

using Attach = AttachedEndpoint;
template<class T, std::size_t InlineCapacity>
class ReportPayload {
public:
    explicit ReportPayload(std::span<const T> values) : _size(values.size())
    {
        if (_size <= InlineCapacity)
            std::ranges::copy(values, _smallStorage.begin());
        else
            _extended.emplace(values.begin(), values.end());
    }

    std::span<const T> view() const
    {
        if (_size <= InlineCapacity)
            return {_smallStorage.data(), _size};
        return *_extended;
    }
    auto begin() const { return view().begin(); }
    auto end() const { return view().end(); }

private:
    std::array<T, InlineCapacity> _smallStorage{};
    std::optional<std::vector<T>> _extended;
    std::size_t _size;
};

struct Report {
    Report(EndpointKey endpoint, const ReportView& view)
        : key(endpoint), changes(view.changes), contacts(view.contacts), motion(view.motion),
          power(view.power), cursor(view.cursor) {}

    EndpointKey key;
    // Keep simultaneous controls and three gyro/accelerometer pairs inline.
    // Larger reports still own a full copy in extended storage.
    ReportPayload<RawChange, 16> changes;
    ReportPayload<Contact, 2> contacts;
    ReportPayload<Motion, 6> motion;
    std::optional<Power> power;
    std::uint64_t cursor;
};
struct Baseline { EndpointKey key; RawBaseline snapshot; };
struct CapabilityUpdate { EndpointKey key; EndpointCapabilities capabilities; };
struct HapticCapabilityUpdate { DeviceId device; std::optional<EndpointKey> owner; };
struct Desync { EndpointKey key; InputGap gap; };
struct Detach { EndpointKey key; };
struct Focus { bool active; };
struct MappingFence { std::shared_ptr<const MappingDatabase> database; };
struct LocalFence { DeviceId id; std::string layout; std::shared_ptr<const MappingSelection> selection; };
struct PlayerFence { DeviceId id; std::optional<unsigned> slot; };
struct NativeCompletion { EndpointKey key; CommandId id; Error error; };
struct OutputNotice { DeviceId device; OutputDone done; };
struct TopologyLoss {};
struct TopologySnapshot { std::vector<AttachedEndpoint> endpoints; };

using RecordData = std::variant<Attach, Report, Baseline, CapabilityUpdate, HapticCapabilityUpdate, Desync, Detach,
    Focus, MappingFence, LocalFence, PlayerFence, NativeCompletion, OutputNotice, TopologyLoss,
    TopologySnapshot>;

struct Record {
    std::uint64_t seq;
    ReportTime time;
    RecordData data;
};

struct ReportBatch {
    std::vector<Record> records;
    std::vector<Record> overflow;
    std::uint64_t cutoff = 0, watermark = 0;
};

class ReportQueue final : public ReportSink {
public:
    ReportQueue(std::size_t reports, std::size_t controls);
    void close();
    bool control(RecordData);
    void outputNotice(OutputNotice);
    void hapticCapability(HapticCapabilityUpdate);
    void focus(bool);
    void drain(ReportBatch&);

    void attached(EndpointKey, EndpointDescriptor, RawBaseline) override;
    void report(EndpointKey, const ReportView&) override;
    void baseline(EndpointKey, RawBaseline) override;
    void capabilitiesChanged(EndpointKey, EndpointCapabilities) override;
    void desynchronized(EndpointKey, InputGap) override;
    void detached(EndpointKey) override;
    void topology(std::vector<AttachedEndpoint>) override;
    void outputCompleted(EndpointKey, CommandId, Error) override;
    // High-bit IDs are private Body tickets. Native workers complete these even when the host does not drain frames.
    void expectBody(EndpointKey, CommandId, const std::shared_ptr<std::atomic<int>>&);
    void expectCompletion(EndpointKey,CommandId,std::weak_ptr<void> lifetime);

private:
    struct EndpointProgress {
        std::uint64_t lostThrough = 0;
        std::optional<Record> gap;
        bool awaitingBaseline = false;
    };

    bool pushControl(RecordData, ReportTime, bool backend);
    void loseTopology(ReportTime);

    std::mutex _mutex;
    std::map<CommandId, std::pair<EndpointKey,std::weak_ptr<std::atomic<int>>>> _bodyReceipts;
    std::map<CommandId,std::pair<EndpointKey,std::weak_ptr<void>>> _completionSlots;
    std::vector<Record> _records;
    std::vector<Record> _overflow;
    std::map<EndpointKey, EndpointProgress> _endpoints;
    std::optional<Record> _topologyLoss;
    std::uint64_t _seq = 0;
    std::size_t _reportLimit, _controlLimit;
    std::size_t _reports = 0, _controls = 0;
    bool _closed = false;
    bool _awaitingTopology = false;
};

} // namespace cc::input::detail
