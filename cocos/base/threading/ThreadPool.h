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

#include "platform/Namespace.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <future>
#include <thread>
#include "SyncEvent.h"
#include "base/Macros.h"
#include "base/std/container/list.h"
#include "concurrentqueue/concurrentqueue.h"

namespace cc {

class CC_DLL ThreadPool final {
public:
    using Task = std::function<void()>;
    using TaskQueue = moodycamel::ConcurrentQueue<Task>;

    // Legacy startup snapshots, saturated to fit their original type.
    static uint8_t const CPU_CORE_COUNT;
    static uint8_t const MAX_THREAD_COUNT;

    ThreadPool() = default;
    ~ThreadPool();
    ThreadPool(ThreadPool const &) = delete;
    ThreadPool(ThreadPool &&) noexcept = delete;
    ThreadPool &operator=(ThreadPool const &) = delete;
    ThreadPool &operator=(ThreadPool &&) noexcept = delete;

    template <typename Function, typename... Args>
    auto dispatchTask(Function &&func, Args &&...args) -> std::future<decltype(func(std::forward<Args>(args)...))>;
    void start();
    void stop();
    // Includes idle workers. Zero before start and after stop.
    uint32_t getWorkerCount() const noexcept { return _workerCount.load(); }

private:
    using Event = ConditionVariable;

    void addThread();
    void stopWorkers();
    void enqueue(Task task);

    TaskQueue _tasks{};
    ccstd::list<std::thread> _workers{};
    Event _event{};
    std::atomic<bool> _running{false};
    std::mutex _lifecycleMutex;
    std::atomic<uint32_t> _workerCount{0};
};

template <typename Function, typename... Args>
auto ThreadPool::dispatchTask(Function &&func, Args &&...args) -> std::future<decltype(func(std::forward<Args>(args)...))> {
    CC_ASSERT(_running);

    using ReturnType = decltype(func(std::forward<Args>(args)...));
    auto task = std::make_shared<std::packaged_task<ReturnType()>>(std::bind(std::forward<Function>(func), std::forward<Args>(args)...));
    enqueue([task]() {
        (*task)();
    });
    return task->get_future();
}

} // namespace cc
