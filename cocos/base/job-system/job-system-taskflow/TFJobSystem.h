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

#pragma once

#include "base/job-system/JobSystemLifetime.h"
#include "base/threading/Parallelism.h"
#include "taskflow/taskflow.hpp"

namespace cc {

class CC_DLL TFJobSystem final {
public:
    static TFJobSystem *getInstance();
    // Stop users of borrowed singleton pointers before destroying the instance.
    static void destroyInstance();

    TFJobSystem() : TFJobSystem(threading::getRecommendedParallelism()) {}
    explicit TFJobSystem(uint32_t threadCount);
    ~TFJobSystem();
    TFJobSystem(const TFJobSystem&) = delete;
    TFJobSystem& operator=(const TFJobSystem&) = delete;

    uint32_t threadCount() const { return static_cast<uint32_t>(_context->executor.num_workers()); }

    // From the lifecycle owner, outside job callbacks: reject new submissions and drain.
    void shutdown();
    // The caller and workers dynamically claim disjoint chunks of [begin,end).
    // Each chunk has at least minChunk elements unless the entire range is smaller.
    // The caller participates. Chunk callbacks may overlap and complete in any order.
    void parallelForRange(uint32_t begin, uint32_t end, uint32_t minChunk,
                          const std::function<void(uint32_t, uint32_t)>& function);

private:
    friend class TFJobGraph;
    struct Context {
        explicit Context(uint32_t count) : executor(count) {}
        void wait(std::future<void>& future);

        job_detail::Admissions admissions;
        tf::Executor executor;
    };
    std::shared_ptr<Context> _context;
};

} // namespace cc
