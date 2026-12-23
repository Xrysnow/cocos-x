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

#include "base/EventListenerKeyboard.h"
#include "base/Macros.h"

NS_CC_BEGIN

const std::string EventListenerKeyboard::LISTENER_ID = "__cc_keyboard";

bool EventListenerKeyboard::checkAvailable()
{
    return _onKeyPressed || _onKeyReleased;
}

cc::IntrusivePtr<EventListenerKeyboard> EventListenerKeyboard::create()
{
    cc::IntrusivePtr ret{new EventListenerKeyboard()};
    if (!(ret->init()))
    {
        return nullptr;
    }
    return ret;
}

void EventListenerKeyboard::setKeyPressedCallback(std::function<void(EventKeyboard::KeyCode, Event*)> callback)
{
    _onKeyPressed = makeCallback(std::move(callback));
}

void EventListenerKeyboard::setKeyReleasedCallback(std::function<void(EventKeyboard::KeyCode, Event*)> callback)
{
    _onKeyReleased = makeCallback(std::move(callback));
}

cc::IntrusivePtr<EventListener> EventListenerKeyboard::clone()
{
    auto ret = create();
    if (!ret)
        return nullptr;

    ret->_onKeyPressed  = copyCallback(_onKeyPressed);
    ret->_onKeyReleased = copyCallback(_onKeyReleased);
    return ret;
}

EventListenerKeyboard::EventListenerKeyboard() = default;

bool EventListenerKeyboard::init()
{
    auto listener = [this](Event* event) {
        auto keyboardEvent = static_cast<EventKeyboard*>(event);
        auto callback = keyboardEvent->_isPressed ? _onKeyPressed : _onKeyReleased;
        if (callback)
            (*callback)(keyboardEvent->_keyCode, event);
    };

    if (EventListener::init(Type::KEYBOARD, LISTENER_ID, listener))
    {
        return true;
    }

    return false;
}

NS_CC_END
