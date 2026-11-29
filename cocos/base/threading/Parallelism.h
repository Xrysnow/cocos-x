#pragma once

#include "platform/PlatformDefine.h"
#include <cstdint>

namespace cc::threading {
// Default for CPU-bound work. Mobile counts available performance cores.
// Desktop reserves one CPU from the available CPU/throughput budget.
// Always returns at least one. Query on the thread that starts the workers.
CC_DLL uint32_t getRecommendedParallelism();
}
