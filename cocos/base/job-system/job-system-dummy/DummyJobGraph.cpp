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

#include "DummyJobGraph.h"

namespace cc {

void DummyGraph::link(size_t precede, size_t after) {
    _nodes.at(after)._predecessors.push_back(&_nodes.at(precede));
}

void DummyGraph::run() {
    for (auto& node : _nodes) node._state = DummyGraphNode::State::READY;
    for (auto& node : _nodes) walk(&node);
}

void DummyGraph::walk(DummyGraphNode *node) {
    using State = DummyGraphNode::State;
    if (node->_state == State::DONE) return;
    // Keep the dependency path on the heap for deep, reverse-insertion-order graphs.
    _path.clear();
    _path.emplace_back(node, 0);
    node->_state = State::VISITING;
    while (!_path.empty()) {
        auto& [current, next] = _path.back();
        if (next == current->_predecessors.size()) {
            current->_callback->execute();
            current->_state = State::DONE;
            _path.pop_back();
            continue;
        }
        auto* predecessor = current->_predecessors[next++];
        if (predecessor->_state == State::DONE) continue;
        if (predecessor->_state == State::VISITING) throw std::logic_error("Cycle in job graph");
        predecessor->_state = State::VISITING;
        _path.emplace_back(predecessor, 0);
    }
}

void DummyJobGraph::makeEdge(uint32_t j1, uint32_t j2) {
    auto access = edit();
    _graph.link(j1, j2);
}

void DummyJobGraph::submit() {
    auto admissions = _admissions.lock();
    if (!admissions) throw std::logic_error("Job system is shut down");
    job_detail::Admissions::Work work(*admissions);
    try {
        _graph.run();
    } catch (...) {
        _failure = std::current_exception();
    }
}

void DummyJobGraph::finish() {
    if (_failure) std::rethrow_exception(std::exchange(_failure, nullptr));
}

} // namespace cc
