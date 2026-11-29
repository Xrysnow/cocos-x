#pragma once

#include <algorithm>
#include <climits>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

namespace cc::system_info::android
{
// Use implementer and part together. Different Arm licensees reuse part numbers.
using CpuModel = std::pair<unsigned, unsigned>;

enum class CoreType { unknown, efficiency, performance };

inline CoreType coreType(CpuModel model)
{
    if (model.first == 0x51) // Qualcomm Kryo Silver, Gold/Prime and Oryon.
    {
        switch (model.second)
        {
        case 0x201: case 0x211: case 0x801: case 0x803: case 0x805:
            return CoreType::efficiency;
        case 0x205: case 0x800: case 0x802: case 0x804:
        case 0x001: case 0x002: case 0x003:
            return CoreType::performance;
        default:
            return CoreType::unknown;
        }
    }
    if (model.first == 0x53 && model.second >= 1 && model.second <= 4) // Exynos M1鈥揗5
        return CoreType::performance;
    if (model.first != 0x41)
        return CoreType::unknown;
    // Arm MIDR part numbers (Linux arch/arm64/include/asm/cputype.h).
    switch (model.second)
    {
    case 0xc07: case 0xd03: case 0xd04: case 0xd05: // A7, A53, A35, A55
    case 0xd46: case 0xd80: case 0xd88: case 0xd8a: case 0xd8f: // A510, A520/AE, C1-Nano, A320
        return CoreType::efficiency;
    case 0xc0f: case 0xc0e: case 0xd07: case 0xd08: case 0xd09: // A15, A17, A57, A72, A73
    case 0xd0a: case 0xd0b: case 0xd0d: case 0xd41: case 0xd4b: // A75 through A78C
    case 0xd47: case 0xd4d: case 0xd81: case 0xd87: // A710, A715, A720, A725
    case 0xd44: case 0xd48: case 0xd4e: case 0xd82: case 0xd85: // X1 through X925
    case 0xd8b: case 0xd8c: case 0xd90: // C1-Pro, C1-Ultra, C1-Premium
        return CoreType::performance;
    default:
        return CoreType::unknown;
    }
}

struct PhysicalCore
{
    CpuModel model;
    unsigned capacity;
    bool available;
};

inline std::optional<uint32_t> countPerformanceCores(std::span<const PhysicalCore> cores)
{
    if (cores.empty())
        return std::nullopt;
    // Classify the whole chip before applying the caller's affinity mask.
    bool allEfficiency = true;
    unsigned maxEfficiency = 0, minPerformance = UINT_MAX;
    for (const auto& core : cores)
    {
        const auto type = coreType(core.model);
        allEfficiency = allEfficiency && type == CoreType::efficiency;
        if (core.capacity && type == CoreType::efficiency)
            maxEfficiency = std::max(maxEfficiency, core.capacity);
        if (core.capacity && type == CoreType::performance)
            minPerformance = std::min(minPerformance, core.capacity);
    }
    const auto model = cores.front().model;
    const bool homogeneous = model != CpuModel{} &&
        std::all_of(cores.begin(), cores.end(), [&](const PhysicalCore& core) { return core.model == model; });
    uint32_t count = 0;
    for (const auto& core : cores)
    {
        if (!core.available)
            continue;
        const auto type = coreType(core.model);
        if (allEfficiency || homogeneous || type == CoreType::performance)
            ++count;
        else if (type == CoreType::unknown)
        {
            // Some kernels withhold MIDR. Use capacities only with identified tiers.
            if (!core.capacity || !maxEfficiency || minPerformance == UINT_MAX || maxEfficiency >= minPerformance)
                return std::nullopt;
            if (core.capacity >= minPerformance)
                ++count;
            else if (core.capacity > maxEfficiency)
                return std::nullopt;
        }
    }
    return count;
}
} // namespace cc::system_info::android
