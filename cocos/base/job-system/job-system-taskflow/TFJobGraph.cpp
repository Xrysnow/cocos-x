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

#include "TFJobGraph.h"

namespace cc {

TFJobGraph::~TFJobGraph() {
    if (_future.valid()) waitUntilReady();
}

uint32_t TFJobGraph::store(tf::Task task) {
    try {
        _tasks.push_back(task);
    } catch (...) {
        _flow.erase(task);
        throw;
    }
    return static_cast<uint32_t>(_tasks.size() - 1);
}

void TFJobGraph::makeEdge(uint32_t j1, uint32_t j2) {
    auto access = edit();
    _tasks.at(j1).precede(_tasks.at(j2));
}

void TFJobGraph::submit() {
    auto context = _context.lock();
    if (!context) throw std::logic_error("Job system is shut down");
    job_detail::Admissions::Work work(context->admissions);
    _future = context->executor.run(_flow);
}

void TFJobGraph::waitUntilReady() {
    if (auto context = _context.lock()) {
        context->wait(_future);
    } else {
        // The system drained its executor before releasing the context.
        _future.wait();
    }
}

void TFJobGraph::finish() {
    waitUntilReady();
    _future.get();
}

} // namespace cc
