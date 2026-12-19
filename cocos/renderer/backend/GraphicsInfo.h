#pragma once

#include "base/Value.h"
#include "renderer/backend/Macros.h"

CC_BACKEND_BEGIN

class DeviceInfo;

// A value copy is safe to use during asynchronous image decoding.
struct GraphicsCapabilities
{
    int maxTextureSize{};
    bool npot{};
    bool etc1{};
    bool etc2{};
    bool s3tc{};
    bool atitc{};
    bool astc{};
    bool pvrtc{};
    bool bgra8888{};
    bool rgba4{};
    bool rgb5a1{};
    bool discardFramebuffer{};
    bool shareableVAO{};
    bool mapBuffer{};
    bool depth24{};
    bool packedDepthStencil{};
};

CC_DLL GraphicsCapabilities getGraphicsCapabilities();
ValueMap getGraphicsSnapshot();

// Renderer lifecycle. These calls only publish owned data.
void publishGraphicsInfo(DeviceInfo& device, int api, bool multithreaded);
void resetGraphicsInfo(bool deviceLost = false);

CC_BACKEND_END
