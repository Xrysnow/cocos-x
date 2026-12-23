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

#include "base/EventListenerTouch.h"
#include "base/EventDispatcher.h"
#include "base/EventTouch.h"
#include "base/Touch.h"

#include <algorithm>

NS_CC_BEGIN

const std::string EventListenerTouchOneByOne::LISTENER_ID = "__cc_touch_one_by_one";

EventListenerTouchOneByOne::EventListenerTouchOneByOne() = default;

EventListenerTouchOneByOne::~EventListenerTouchOneByOne()
{
    CCLOGINFO("In the destructor of EventListenerTouchOneByOne, %p", this);
}

bool EventListenerTouchOneByOne::init()
{
    if (EventListener::init(Type::TOUCH_ONE_BY_ONE, LISTENER_ID, nullptr))
    {
        return true;
    }

    return false;
}

void EventListenerTouchOneByOne::setSwallowTouches(bool needSwallow)
{
    _needSwallow = needSwallow;
}

bool EventListenerTouchOneByOne::isSwallowTouches()
{
    return _needSwallow;
}

cc::IntrusivePtr<EventListenerTouchOneByOne> EventListenerTouchOneByOne::create()
{
    cc::IntrusivePtr ret{new EventListenerTouchOneByOne()};
    if (!(ret->init()))
    {
        return nullptr;
    }
    return ret;
}

bool EventListenerTouchOneByOne::checkAvailable()
{
    return static_cast<bool>(_onTouchBegan);
}

void EventListenerTouchOneByOne::setTouchBeganCallback(std::function<bool(Touch*, Event*)> callback)
{
    _onTouchBegan = makeCallback(std::move(callback));
}

void EventListenerTouchOneByOne::setTouchMovedCallback(std::function<void(Touch*, Event*)> callback)
{
    _onTouchMoved = makeCallback(std::move(callback));
}

void EventListenerTouchOneByOne::setTouchEndedCallback(std::function<void(Touch*, Event*)> callback)
{
    _onTouchEnded = makeCallback(std::move(callback));
}

void EventListenerTouchOneByOne::setTouchCancelledCallback(std::function<void(Touch*, Event*)> callback)
{
    _onTouchCancelled = makeCallback(std::move(callback));
}

cc::IntrusivePtr<EventListener> EventListenerTouchOneByOne::clone()
{
    auto ret = create();
    if (!ret)
        return nullptr;

    ret->_onTouchBegan     = copyCallback(_onTouchBegan);
    ret->_onTouchMoved     = copyCallback(_onTouchMoved);
    ret->_onTouchEnded     = copyCallback(_onTouchEnded);
    ret->_onTouchCancelled = copyCallback(_onTouchCancelled);
    // Claims belong to this registration, never to the clone.
    ret->_needSwallow = _needSwallow;
    return ret;
}

/////////

const std::string EventListenerTouchAllAtOnce::LISTENER_ID = "__cc_touch_all_at_once";

EventListenerTouchAllAtOnce::EventListenerTouchAllAtOnce() = default;

EventListenerTouchAllAtOnce::~EventListenerTouchAllAtOnce()
{
    CCLOGINFO("In the destructor of EventListenerTouchAllAtOnce, %p", this);
}

bool EventListenerTouchAllAtOnce::init()
{
    if (EventListener::init(Type::TOUCH_ALL_AT_ONCE, LISTENER_ID, nullptr))
    {
        return true;
    }

    return false;
}

cc::IntrusivePtr<EventListenerTouchAllAtOnce> EventListenerTouchAllAtOnce::create()
{
    cc::IntrusivePtr ret{new EventListenerTouchAllAtOnce()};
    if (!(ret->init()))
    {
        return nullptr;
    }
    return ret;
}

bool EventListenerTouchAllAtOnce::checkAvailable()
{
    return _onTouchesBegan || _onTouchesMoved || _onTouchesEnded || _onTouchesCancelled;
}

void EventListenerTouchAllAtOnce::setTouchesBeganCallback(std::function<void(const std::vector<Touch*>&, Event*)> callback)
{
    _onTouchesBegan = makeCallback(std::move(callback));
}

void EventListenerTouchAllAtOnce::setTouchesMovedCallback(std::function<void(const std::vector<Touch*>&, Event*)> callback)
{
    _onTouchesMoved = makeCallback(std::move(callback));
}

void EventListenerTouchAllAtOnce::setTouchesEndedCallback(std::function<void(const std::vector<Touch*>&, Event*)> callback)
{
    _onTouchesEnded = makeCallback(std::move(callback));
}

void EventListenerTouchAllAtOnce::setTouchesCancelledCallback(std::function<void(const std::vector<Touch*>&, Event*)> callback)
{
    _onTouchesCancelled = makeCallback(std::move(callback));
}

cc::IntrusivePtr<EventListener> EventListenerTouchAllAtOnce::clone()
{
    auto ret = create();
    if (!ret)
        return nullptr;

    ret->_onTouchesBegan     = copyCallback(_onTouchesBegan);
    ret->_onTouchesMoved     = copyCallback(_onTouchesMoved);
    ret->_onTouchesEnded     = copyCallback(_onTouchesEnded);
    ret->_onTouchesCancelled = copyCallback(_onTouchesCancelled);
    return ret;
}

NS_CC_END
