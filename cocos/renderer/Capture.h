#pragma once

#include "base/RefPtr.h"
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace cc
{
class Image;
class RenderTexture;

namespace detail
{
// The renderer and writer own only file data. The callback stays on the main thread.
enum class ScreenResult { PENDING, SAVED, FAILED };

struct ScreenFile
{
    explicit ScreenFile(std::string filename) : path(std::move(filename)) {}
    ~ScreenFile()
    {
        // Dropped listener, failed submission or cancelled readback.
        if (result)
        {
            auto pending = ScreenResult::PENDING;
            result->compare_exchange_strong(pending, ScreenResult::FAILED);
        }
    }

    void finish(bool saved) const
    {
        if (result)
            result->store(saved ? ScreenResult::SAVED : ScreenResult::FAILED);
    }

    std::string path;
    std::shared_ptr<std::atomic<ScreenResult>> result;
};

bool queueNodeCapture(RenderTexture* target, std::function<void(IntrusivePtr<Image>)> callback);
} // namespace detail
} // namespace cc
