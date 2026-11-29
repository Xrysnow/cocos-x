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

#include "DummyJobSystem.h"
#include "base/job-system/JobGraphBase.h"
#include "base/std/container/deque.h"
#include "base/std/container/vector.h"
#include <exception>
#include <utility>

namespace cc {

class DummyGraphNodeTaskItf {
public:
    virtual ~DummyGraphNodeTaskItf() = default;
    virtual void execute() = 0;
};

template <class Fn>
class DummyGraphNodeTaskImpl final : public DummyGraphNodeTaskItf {
public:
    template <class F>
    explicit DummyGraphNodeTaskImpl(F&& fn) : _task(std::forward<F>(fn)) {}
    void execute() override { _task(); }

private:
    Fn _task;
};

class CC_DLL DummyGraphNode final {
public:
    DummyGraphNode() = default;
    DummyGraphNode(const DummyGraphNode&) = delete;
    DummyGraphNode& operator=(const DummyGraphNode&) = delete;

private:
    friend class DummyGraph;
    enum class State { READY, VISITING, DONE };
    std::unique_ptr<DummyGraphNodeTaskItf> _callback;
    ccstd::vector<DummyGraphNode*> _predecessors;
    State _state = State::READY;
};

class CC_DLL DummyGraph final {
public:
    DummyGraph() = default;
    DummyGraph(const DummyGraph&) = delete;
    DummyGraph& operator=(const DummyGraph&) = delete;

    template <class Fn>
    size_t addNode(Fn&& fn) {
        auto callback = std::make_unique<DummyGraphNodeTaskImpl<std::decay_t<Fn>>>(std::forward<Fn>(fn));
        _nodes.emplace_back()._callback = std::move(callback);
        return _nodes.size() - 1;
    }

    void run();
    void link(size_t precede, size_t after);
    void walk(DummyGraphNode *node);
    void clear() {
        _path.clear();
        _nodes.clear();
    }

private:
    ccstd::deque<DummyGraphNode> _nodes; // edges point to nodes in this graph
    ccstd::vector<std::pair<DummyGraphNode*, size_t>> _path;
};

class CC_DLL DummyJobGraph final : public JobGraphBase {
public:
    explicit DummyJobGraph(DummyJobSystem *system)
    : _admissions((system ? system : DummyJobSystem::getInstance())->_admissions) {}

    template <typename Function>
    uint32_t createJob(Function&& func) {
        auto access = edit();
        return static_cast<uint32_t>(_graph.addNode(std::forward<Function>(func)));
    }

    template <typename Function>
    uint32_t createForEachIndexJob(uint32_t begin, uint32_t end, uint32_t step, Function&& func) {
        if (step == 0) throw std::invalid_argument("Job index step must be positive");
        return createJob([fn = std::forward<Function>(func), begin, end, step]() mutable {
            for (uint64_t i = begin; i < end; i += step) fn(static_cast<uint32_t>(i));
        });
    }

    void makeEdge(uint32_t j1, uint32_t j2);

private:
    void submit() override;
    void finish() override;

    std::weak_ptr<job_detail::Admissions> _admissions;
    DummyGraph _graph;
    std::exception_ptr _failure;
};

} // namespace cc
