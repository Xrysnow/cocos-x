#include "renderer/backend/GraphicsInfo.h"

#include "base/ccConfig.h"
#include "platform/SystemInfoInternal.h"
#include "renderer/backend/DeviceInfo.h"

#include <mutex>
#include <utility>

CC_BACKEND_BEGIN
namespace
{
struct GraphicsState
{
    std::mutex mutex;
    GraphicsCapabilities capabilities;
    ValueMap snapshot;
    bool deviceLost{};
};

GraphicsState& graphicsState()
{
    static GraphicsState state;
    return state;
}
} // namespace

GraphicsCapabilities getGraphicsCapabilities()
{
    auto& state = graphicsState();
    const std::lock_guard lock(state.mutex);
    return state.capabilities;
}

ValueMap getGraphicsSnapshot()
{
    auto& state = graphicsState();
    const std::lock_guard lock(state.mutex);
    if (state.snapshot.empty())
        return system_info::failure(state.deviceLost ? "deviceLost" : "unavailable", "graphics device");
    return state.snapshot;
}

void publishGraphicsInfo(DeviceInfo& device, int api, bool multithreaded)
{
    GraphicsCapabilities caps;
    caps.maxTextureSize      = device.getMaxTextureSize();
    caps.npot                = true;
    caps.etc1                = device.checkForFeatureSupported(FeatureType::ETC1);
    caps.etc2                = device.checkForFeatureSupported(FeatureType::ETC2);
    caps.s3tc                = device.checkForFeatureSupported(FeatureType::S3TC);
    caps.atitc               = device.checkForFeatureSupported(FeatureType::AMD_COMPRESSED_ATC);
    caps.astc                = device.checkForFeatureSupported(FeatureType::ASTC);
    caps.pvrtc               = device.checkForFeatureSupported(FeatureType::PVRTC);
    caps.bgra8888            = device.checkForFeatureSupported(FeatureType::IMG_FORMAT_BGRA8888);
    caps.rgba4               = device.checkForFeatureSupported(FeatureType::RGBA4);
    caps.rgb5a1              = device.checkForFeatureSupported(FeatureType::RGB5A1);
    caps.discardFramebuffer  = device.checkForFeatureSupported(FeatureType::DISCARD_FRAMEBUFFER);
    caps.depth24             = device.checkForFeatureSupported(FeatureType::DEPTH24);
    caps.packedDepthStencil  = device.checkForFeatureSupported(FeatureType::PACKED_DEPTH_STENCIL);
#if CC_TEXTURE_ATLAS_USE_VAO
    caps.shareableVAO        = device.checkForFeatureSupported(FeatureType::VAO);
#endif
#if defined(CC_USE_GLES) && !defined(__APPLE__)
    caps.mapBuffer           = device.checkForFeatureSupported(FeatureType::MAPBUFFER);
#else
    caps.mapBuffer           = true;
#endif

    ValueMap result;
    result["api"] = api;
    result["multithreaded"] = multithreaded;
    const auto name = [&result](const char* key, const char* text)
    {
        if (text && *text)
            result[key] = text;
        else
            system_info::missing(result, key, "unknown");
    };
    name("vendor", device.getVendor());
    name("renderer", device.getRenderer());
    name("deviceName", device.getVersion());
    if (const char* extensions = device.getExtension(); extensions && *extensions)
        result["extensions"] = extensions;
    else
        system_info::missing(result, "extensions", "unavailable");

    ValueMap limits;
    const auto limit = [&result, &limits](const char* key, const char* path, int value)
    {
        if (value > 0)
            limits[key] = value;
        else
            system_info::missing(result, path, "unavailable");
    };
    limit("maxTextureSize", "limits.maxTextureSize", caps.maxTextureSize);
    limit("maxVertexAttributes", "limits.maxVertexAttributes", device.getMaxAttributes());
    limit("maxTextureUnits", "limits.maxTextureUnits", device.getMaxTextureUnits());
    limit("maxSamplesAllowed", "limits.maxSamplesAllowed", device.getMaxSamplesAllowed());
    result["limits"] = std::move(limits);
    result["features"] = ValueMap{
        {"npot", Value(caps.npot)}, {"etc1", Value(caps.etc1)}, {"etc2", Value(caps.etc2)},
        {"s3tc", Value(caps.s3tc)}, {"atitc", Value(caps.atitc)}, {"astc", Value(caps.astc)},
        {"pvrtc", Value(caps.pvrtc)}, {"bgra8888", Value(caps.bgra8888)},
        {"rgba4", Value(caps.rgba4)}, {"rgb5a1", Value(caps.rgb5a1)},
        {"discardFramebuffer", Value(caps.discardFramebuffer)}, {"shareableVAO", Value(caps.shareableVAO)},
        {"mapBuffer", Value(caps.mapBuffer)}, {"depth24", Value(caps.depth24)},
        {"packedDepthStencil", Value(caps.packedDepthStencil)}
    };
    result = system_info::finish(std::move(result), {});

    auto& state = graphicsState();
    const std::lock_guard lock(state.mutex);
    state.capabilities = caps;
    state.snapshot = std::move(result);
    state.deviceLost = false;
}

void resetGraphicsInfo(bool deviceLost)
{
    auto& state = graphicsState();
    const std::lock_guard lock(state.mutex);
    state.snapshot.clear();
    state.capabilities = {};
    state.deviceLost = deviceLost;
}

CC_BACKEND_END
