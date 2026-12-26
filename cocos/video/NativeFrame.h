#pragma once
#include "NativeOutput.h"
#if CC_VIDEO_DMABUF
#include "linux/DmaFrame.h"
#endif
#if CC_VIDEO_NATIVE_OUTPUT && defined(__APPLE__)
#include "apple/VTFrame.h"
#elif CC_VIDEO_NATIVE_OUTPUT && defined(__ANDROID__)
#include "android/AhbFrame.h"
#elif CC_VIDEO_NATIVE_OUTPUT && defined(_WIN32)
#include "windows/D3DFrame.h"
#else
#include <memory>
namespace video::native
{
	inline int queueCapacity(const std::shared_ptr<Reader>&) { return 0; }
}
#endif
