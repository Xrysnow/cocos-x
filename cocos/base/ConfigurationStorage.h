#pragma once

#include "base/Value.h"

namespace cc::detail::configuration
{
enum class LoadResult
{
    Loaded,
    Retry,
    Failed
};

// A missing file loads an empty map.
LoadResult load(ValueMap& values);
bool save(const ValueMap& values);
bool equal(const Value& a, const Value& b);
} // namespace cc::detail::configuration
