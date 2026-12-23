/****************************************************************************
 Copyright (c) 2013-2016 Chukong Technologies Inc.
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.

 https://axmolengine.github.io/

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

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

#include "base/EventListenerAcceleration.h"
#include "base/EventAcceleration.h"
#include "base/Console.h"

NS_CC_BEGIN

const std::string EventListenerAcceleration::LISTENER_ID = "__cc_acceleration";

EventListenerAcceleration::EventListenerAcceleration() {}

EventListenerAcceleration::~EventListenerAcceleration()
{
    CCLOGINFO("In the destructor of AccelerationEventListener. %p", this);
}

cc::IntrusivePtr<EventListenerAcceleration> EventListenerAcceleration::create(std::function<void(EventAcceleration*)> callback)
{
    cc::IntrusivePtr ret{new EventListenerAcceleration()};
    if (!ret->init(std::move(callback)))
        return nullptr;
    return ret;
}

bool EventListenerAcceleration::init(std::function<void(EventAcceleration*)> callback)
{
    auto listener = [this](Event* event) {
        if (auto fn = _onAcceleration)
            (*fn)(static_cast<EventAcceleration*>(event));
    };
    if (!EventListener::init(Type::ACCELERATION, LISTENER_ID, listener))
        return false;
    setAccelerationCallback(std::move(callback));
    return true;
}

void EventListenerAcceleration::setAccelerationCallback(std::function<void(EventAcceleration*)> callback)
{
    _onAcceleration = makeCallback(std::move(callback));
}

cc::IntrusivePtr<EventListener> EventListenerAcceleration::clone()
{
    return create(_onAcceleration ? *_onAcceleration : std::function<void(EventAcceleration*)>{});
}

bool EventListenerAcceleration::checkAvailable()
{
    return static_cast<bool>(_onAcceleration);
}

NS_CC_END
