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

#include "base/EventListenerMouse.h"

NS_CC_BEGIN

const std::string EventListenerMouse::LISTENER_ID = "__cc_mouse";

bool EventListenerMouse::checkAvailable()
{
    return true;
}

cc::IntrusivePtr<EventListenerMouse> EventListenerMouse::create()
{
    cc::IntrusivePtr ret{new EventListenerMouse()};
    if (!(ret->init()))
    {
        return nullptr;
    }
    return ret;
}

void EventListenerMouse::setMouseDownCallback(std::function<void(EventMouse*)> callback)
{
    _onMouseDown = makeCallback(std::move(callback));
}

void EventListenerMouse::setMouseUpCallback(std::function<void(EventMouse*)> callback)
{
    _onMouseUp = makeCallback(std::move(callback));
}

void EventListenerMouse::setMouseMoveCallback(std::function<void(EventMouse*)> callback)
{
    _onMouseMove = makeCallback(std::move(callback));
}

void EventListenerMouse::setMouseScrollCallback(std::function<void(EventMouse*)> callback)
{
    _onMouseScroll = makeCallback(std::move(callback));
}

cc::IntrusivePtr<EventListener> EventListenerMouse::clone()
{
    auto ret = create();
    if (!ret)
        return nullptr;

    ret->_onMouseDown   = copyCallback(_onMouseDown);
    ret->_onMouseUp     = copyCallback(_onMouseUp);
    ret->_onMouseMove   = copyCallback(_onMouseMove);
    ret->_onMouseScroll = copyCallback(_onMouseScroll);
    return ret;
}

EventListenerMouse::EventListenerMouse() = default;

bool EventListenerMouse::init()
{
    auto listener = [this](Event* event) {
        auto mouseEvent = static_cast<EventMouse*>(event);
        switch (mouseEvent->_mouseEventType)
        {
        case EventMouse::MouseEventType::MOUSE_DOWN:
            if (auto callback = _onMouseDown)
                (*callback)(mouseEvent);
            break;
        case EventMouse::MouseEventType::MOUSE_UP:
            if (auto callback = _onMouseUp)
                (*callback)(mouseEvent);
            break;
        case EventMouse::MouseEventType::MOUSE_MOVE:
            if (auto callback = _onMouseMove)
                (*callback)(mouseEvent);
            break;
        case EventMouse::MouseEventType::MOUSE_SCROLL:
            if (auto callback = _onMouseScroll)
                (*callback)(mouseEvent);
            break;
        default:
            break;
        }
    };

    if (EventListener::init(Type::MOUSE, LISTENER_ID, listener))
    {
        return true;
    }

    return false;
}

NS_CC_END
