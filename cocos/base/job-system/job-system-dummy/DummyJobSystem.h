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

#include "base/Macros.h"
#include "base/job-system/JobSystemLifetime.h"
#include <functional>

namespace cc {

using DummyJobToken = size_t;

class CC_DLL DummyJobSystem final {
public:
    static DummyJobSystem *getInstance();
    static void destroyInstance();

    DummyJobSystem() = default;
    explicit DummyJobSystem(uint32_t /*threadCount*/) {}
    ~DummyJobSystem() { shutdown(); }
    DummyJobSystem(const DummyJobSystem&) = delete;
    DummyJobSystem& operator=(const DummyJobSystem&) = delete;

    uint32_t threadCount() const { return 1; }
    void shutdown() { _admissions->close(); }
    void parallelForRange(uint32_t begin, uint32_t end, uint32_t minChunk,
                          const std::function<void(uint32_t, uint32_t)>& function);

private:
    friend class DummyJobGraph;
    std::shared_ptr<job_detail::Admissions> _admissions = std::make_shared<job_detail::Admissions>();
};

} // namespace cc
