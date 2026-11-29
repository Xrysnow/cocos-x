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

#include "TFJobSystem.h"
#include "base/job-system/JobGraphBase.h"
#include "base/std/container/deque.h"
#include "taskflow/algorithm/for_each.hpp"

namespace cc {

using TFJobToken = void;

class CC_DLL TFJobGraph final : public JobGraphBase {
public:
    explicit TFJobGraph(TFJobSystem *system) noexcept : _context(system->_context) {}
    ~TFJobGraph();

    template <typename Function>
    uint32_t createJob(Function&& func) {
        auto access = edit();
        return store(_flow.emplace(std::forward<Function>(func)));
    }

    template <typename Function>
    uint32_t createForEachIndexJob(uint32_t begin, uint32_t end, uint32_t step, Function&& func) {
        auto access = edit();
        if (step == 0) throw std::invalid_argument("Job index step must be positive");
        // Widen Taskflow's intermediate distance calculation at the uint32_t boundary.
        return store(_flow.for_each_index(uint64_t{begin}, uint64_t{end}, uint64_t{step},
            [fn = std::forward<Function>(func)](uint64_t index) mutable { fn(static_cast<uint32_t>(index)); }));
    }

    void makeEdge(uint32_t j1, uint32_t j2);

private:
    uint32_t store(tf::Task task);
    void submit() override;
    void finish() override;
    void waitUntilReady();

    std::weak_ptr<TFJobSystem::Context> _context;
    tf::Taskflow _flow;
    ccstd::deque<tf::Task> _tasks;
    std::future<void> _future;
};

} // namespace cc
