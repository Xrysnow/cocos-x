#pragma once

#include "base/Configuration.h"
#include "gfx/backend/gfx-base/GFXDef-common.h"
#include <optional>
#include <string_view>

namespace cc::detail::configuration
{
constexpr std::optional<gfx::API> parseBackend(std::string_view name)
{
    if (name == "gles3")
        return gfx::API::GLES3;
    if (name == "metal")
        return gfx::API::METAL;
    if (name == "vulkan")
        return gfx::API::VULKAN;
    return std::nullopt;
}

inline gfx::API preferredBackend(const Configuration& config)
{
    const auto value = config.getValue("cocos.gfx.desired_api");
    // The built-in always has a valid default. UNKNOWN requests an empty device.
    return parseBackend(value.asStringRef()).value_or(gfx::API::VULKAN);
}
} // namespace cc::detail::configuration
