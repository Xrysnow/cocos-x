#pragma once
#include "VideoAsync.h"
#include "platform/PlatformConfig.h"
#include <algorithm>

// Linux always keeps a CPU readback path for unsupported devices and layouts.
#if CC_TARGET_PLATFORM == CC_PLATFORM_LINUX && CC_ENABLE_VIDEO_TEXTURE && !defined(__OHOS__)
#define CC_VIDEO_LINUX_READBACK 1
#else
#define CC_VIDEO_LINUX_READBACK 0
#endif

#if CC_VIDEO_LINUX_READBACK && defined(CC_USE_VULKAN)
#define CC_VIDEO_DMABUF 1
#else
#define CC_VIDEO_DMABUF 0
#endif

#if defined(__APPLE__) && defined(CC_USE_METAL) && CC_ENABLE_VIDEO_TEXTURE
#define CC_VIDEO_VT 1
#else
#define CC_VIDEO_VT 0
#endif

#if CC_VIDEO_VT
#define CC_VIDEO_NATIVE_OUTPUT 1
namespace video::vt { struct Reader; struct Image; }
namespace video { namespace native = vt; }
#elif defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
#define CC_VIDEO_NATIVE_OUTPUT 1
namespace video::ahb { struct Reader; struct Image; }
namespace video { namespace native = ahb; }
#elif defined(_WIN32) && CC_ENABLE_VIDEO_TEXTURE
#define CC_VIDEO_NATIVE_OUTPUT 1
namespace video::d3d { struct Reader; struct Image; }
namespace video { namespace native = d3d; }
#else
#define CC_VIDEO_NATIVE_OUTPUT 0
namespace video::native { struct Reader; struct Image; }
#endif

namespace video
{
	// Enough lead for a mid-GOP restart at 1080p30. The current picture
	// occupies one slot too, so round fractional capacity up (five slots at
	// UHD, four available for lookahead). These are native, not RGBA slots.
	constexpr int maxQueuedImages = PlaybackOptions::maxQueueDepth;
	constexpr int nativeQueueDepth(std::size_t width, std::size_t height, int requested = 0)
	{
		constexpr std::size_t pixels = 1920u * 1080u * maxQueuedImages;
		if (!width || !height || !PlaybackOptions::validQueueDepth(requested))
			return 0;
		if (requested)
			return requested;
		return static_cast<int>(std::clamp<std::size_t>(1 + (pixels - 1) / width / height, 2, maxQueuedImages));
	}
}
