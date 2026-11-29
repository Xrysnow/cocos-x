/****************************************************************************
 Copyright (c) 2020-2023 Xiamen Yaji Software Co., Ltd.

 http://www.cocos.com

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights to
 use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 of the Software, and to permit persons to whom the Software is furnished to do so,
 subject to the following conditions:

 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
****************************************************************************/

#include "TFJobSystem.h"
#include "base/Log.h"
#include <atomic>

namespace cc {
namespace {
job_detail::Singleton<TFJobSystem>& singleton() {
    static job_detail::Singleton<TFJobSystem> instance;
    return instance;
}
} // namespace

TFJobSystem* TFJobSystem::getInstance() { return singleton().get(); }
void TFJobSystem::destroyInstance() { singleton().destroy(); }

TFJobSystem::TFJobSystem(uint32_t threadCount)
: _context(std::make_shared<Context>(threadCount)) {
    CC_LOG_INFO("Taskflow Job system initialized: %u worker threads", threadCount);
}

TFJobSystem::~TFJobSystem() { shutdown(); }

void TFJobSystem::shutdown() {
    _context->admissions.close();
    _context->executor.wait_for_all();
}

void TFJobSystem::Context::wait(std::future<void>& future) {
    if (executor.this_worker_id() >= 0) {
        // A worker waiting on a child graph must be able to run that graph, even with one worker.
        executor.corun_until([&future] {
            return future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
        });
    } else {
        future.wait();
    }
}

void TFJobSystem::parallelForRange(uint32_t begin, uint32_t end, uint32_t minChunk,
                                   const std::function<void(uint32_t, uint32_t)>& function) {
    job_detail::Admissions::Work work(_context->admissions);
    if (minChunk == 0) throw std::invalid_argument("Minimum job chunk must be positive");
    if (begin >= end) return;

    const uint64_t count = end - begin;
    const uint64_t participants = std::min(count / minChunk, uint64_t{threadCount()} + 1);
    if (participants <= 1) {
        function(begin, end);
        return;
    }

    // Reserve one chunk so the caller participates even if workers start immediately.
    const uint32_t callerEnd = begin + minChunk;
    std::atomic<uint32_t> next{callerEnd};
    auto consume = [&] {
        uint32_t first = next.load(std::memory_order_relaxed);
        while (first < end) {
            const uint32_t remaining = end - first;
            // Start with larger chunks, then approach minChunk and absorb any short tail.
            const auto size = std::max(minChunk, static_cast<uint32_t>(remaining / (2 * participants)));
            const uint32_t last = remaining - size < minChunk ? end : first + size;
            if (next.compare_exchange_weak(first, last, std::memory_order_relaxed)) {
                function(first, last);
                first = next.load(std::memory_order_relaxed);
            }
        }
    };

    tf::Taskflow flow;
    for (uint64_t i = 1; i < participants; ++i) {
        flow.emplace(consume);
    }
    std::future<void> future = _context->executor.run(flow);
    try {
        function(begin, callerEnd);
        consume();
    } catch (...) {
        _context->wait(future);
        throw;
    }
    _context->wait(future);
    future.get();
}

} // namespace cc
