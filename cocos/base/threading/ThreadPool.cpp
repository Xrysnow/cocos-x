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

#include "ThreadPool.h"
#include "base/threading/Parallelism.h"
#include "platform/SystemInfo.h"

namespace cc {

uint8_t const ThreadPool::CPU_CORE_COUNT = static_cast<uint8_t>(
    std::min<uint32_t>(SystemInfo::getAvailableCpuCount().value_or(1), UINT8_MAX));
uint8_t const ThreadPool::MAX_THREAD_COUNT = CPU_CORE_COUNT > 1 ? CPU_CORE_COUNT - 1 : 1;

ThreadPool::~ThreadPool() { stop(); }

void ThreadPool::start() {
    std::lock_guard lock(_lifecycleMutex);
    if (_running) {
        return;
    }

    const auto count = threading::getRecommendedParallelism();
    _running = true;
    try {
        for (uint32_t i = 0; i < count; ++i) {
            addThread();
            ++_workerCount;
        }
    } catch (...) {
        stopWorkers();
        throw;
    }
}

void ThreadPool::stop() {
    std::lock_guard lock(_lifecycleMutex);
    stopWorkers();
}

void ThreadPool::stopWorkers() {
    if (!_running) {
        return;
    }

    _running = false;
    _event.signalAll();

    for (auto &worker : _workers) {
        if (worker.joinable()) {
            worker.join();
        }
    }

    _workers.clear();
}

void ThreadPool::addThread() {
    auto workerLoop = [this]() {
        while (_running) {
            Task task = nullptr;

            if (_tasks.try_dequeue(task)) {
                task();
            } else {
                // Double Check
                _event.wait([this]() {
                    return !_running || _tasks.size_approx() != 0;
                });
            }
        }
        --_workerCount;
    };

    _workers.emplace_back(workerLoop);
}

void ThreadPool::enqueue(Task task) {
    if (!_tasks.enqueue(std::move(task)))
        throw std::bad_alloc();
    _event.signal();
}

} // namespace cc
