#include "base/threading/Parallelism.h"
#include "platform/SystemInfoInternal.h"
#include <algorithm>
#include <cmath>

namespace cc {
#if CC_TARGET_PLATFORM != CC_PLATFORM_MAC && CC_TARGET_PLATFORM != CC_PLATFORM_IOS
namespace {
std::optional<uint32_t> allowedCount(const ValueMap& limits) {
    const auto found = limits.find("allowedCpus");
    if (found == limits.end()) return std::nullopt;
    const auto count = found->second.asValueVector().size();
    if (!count || count > UINT32_MAX) return std::nullopt;
    return static_cast<uint32_t>(count);
}
}

std::optional<uint32_t> SystemInfo::getAvailableCpuCount() {
    ValueMap affinity;
    system_info::readCpuAffinity(affinity);
    return allowedCount(affinity);
}
#endif

uint32_t threading::getRecommendedParallelism() {
#ifdef CC_PLATFORM_MOBILE
    return std::max(1u, system_info::readPerformanceCoreCount().value_or(1));
#else
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
    const auto budget = SystemInfo::getAvailableCpuCount().value_or(1);
#else
    const auto limits = system_info::readLimits();
    auto budget = allowedCount(limits).value_or(1);
    if (const auto it = limits.find("cpuQuota"); it != limits.end()) {
        const double quota = it->second.asDouble();
        if (quota > 0 && quota < budget)
            budget = static_cast<uint32_t>(std::ceil(quota));
    }
#endif
    return budget > 1 ? budget - 1 : 1;
#endif
}
} // namespace cc
