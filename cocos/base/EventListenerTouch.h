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

#ifndef __cocos_libs__CCTouchEventListener__
#define __cocos_libs__CCTouchEventListener__

#include "base/EventListener.h"
#include <vector>

/**
 * @addtogroup base
 * @{
 */

NS_CC_BEGIN

class Touch;

/** @class EventListenerTouchOneByOne
 * @brief Single touch event listener.
 * @js cc._EventListenerTouchOneByOne
 */
class CC_DLL EventListenerTouchOneByOne : public EventListener
{
public:
    static const std::string LISTENER_ID;

    /** Create a one by one touch event listener.
     */
    static cc::IntrusivePtr<EventListenerTouchOneByOne> create();

    /**
     * Destructor.
     * @js NA
     */
    virtual ~EventListenerTouchOneByOne();

    /** Whether or not to swall touches.
     *
     * @param needSwallow True if needs to swall touches.
     */
    void setSwallowTouches(bool needSwallow);
    /** Is swall touches or not.
     *
     * @return True if needs to swall touches.
     */
    bool isSwallowTouches();

    /// Overrides
    virtual cc::IntrusivePtr<EventListener> clone() override;
    virtual bool checkAvailable() override;

    void setTouchBeganCallback(std::function<bool(Touch*, Event*)> callback);
    void setTouchMovedCallback(std::function<void(Touch*, Event*)> callback);
    void setTouchEndedCallback(std::function<void(Touch*, Event*)> callback);
    void setTouchCancelledCallback(std::function<void(Touch*, Event*)> callback);

    EventListenerTouchOneByOne();
    bool init();

private:
    CallbackSlot<bool(Touch*, Event*)> _onTouchBegan;
    CallbackSlot<void(Touch*, Event*)> _onTouchMoved;
    CallbackSlot<void(Touch*, Event*)> _onTouchEnded;
    CallbackSlot<void(Touch*, Event*)> _onTouchCancelled;

    std::vector<Touch*> _claimedTouches;
    bool _needSwallow = false;

    friend class EventDispatcher;
};

/** @class EventListenerTouchAllAtOnce
 * @brief Multiple touches event listener.
 */
class CC_DLL EventListenerTouchAllAtOnce : public EventListener
{
public:
    static const std::string LISTENER_ID;

    /** Create a all at once event listener.
     *
     * @return An owned EventListenerTouchAllAtOnce object.
     */
    static cc::IntrusivePtr<EventListenerTouchAllAtOnce> create();
    /** Destructor.
     * @js NA
     */
    virtual ~EventListenerTouchAllAtOnce();

    /// Overrides
    virtual cc::IntrusivePtr<EventListener> clone() override;
    virtual bool checkAvailable() override;

    void setTouchesBeganCallback(std::function<void(const std::vector<Touch*>&, Event*)> callback);
    void setTouchesMovedCallback(std::function<void(const std::vector<Touch*>&, Event*)> callback);
    void setTouchesEndedCallback(std::function<void(const std::vector<Touch*>&, Event*)> callback);
    void setTouchesCancelledCallback(std::function<void(const std::vector<Touch*>&, Event*)> callback);

    EventListenerTouchAllAtOnce();
    bool init();

private:
    CallbackSlot<void(const std::vector<Touch*>&, Event*)> _onTouchesBegan;
    CallbackSlot<void(const std::vector<Touch*>&, Event*)> _onTouchesMoved;
    CallbackSlot<void(const std::vector<Touch*>&, Event*)> _onTouchesEnded;
    CallbackSlot<void(const std::vector<Touch*>&, Event*)> _onTouchesCancelled;

    friend class EventDispatcher;
};

NS_CC_END

// end of base group
/// @}

#endif /* defined(__cocos_libs__CCTouchEventListener__) */
