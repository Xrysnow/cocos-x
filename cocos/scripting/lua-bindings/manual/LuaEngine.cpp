/****************************************************************************
 Copyright (c) 2012      cocos2d-x.org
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

#include "scripting/lua-bindings/manual/LuaEngine.h"
#include "scripting/lua-bindings/manual/tolua_fix.h"

#include "extensions/GUI/CCControlExtension/CCControl.h"
#include "scripting/lua-bindings/manual/base/cclua_base_manual.hpp"
#include "scripting/lua-bindings/manual/ui/cclua_ui_manual.hpp"
#include "base/Director.h"
#include "base/EventCustom.h"

NS_CC_BEGIN

LuaEngine* LuaEngine::_defaultEngine = nullptr;

LuaEngine* LuaEngine::getInstance(void)
{
    if (!_defaultEngine)
    {
        _defaultEngine = new LuaEngine();
        _defaultEngine->init();
    }
    return _defaultEngine;
}

LuaEngine::~LuaEngine(void)
{
    CC_SAFE_RELEASE(_stack);
    _defaultEngine = nullptr;
}

bool LuaEngine::init(void)
{
    cc::IntrusivePtr<LuaStack> stack;
    _stack = (stack = LuaStack::create()).get();
    _stack->retain();
    return true;
}

void LuaEngine::addSearchPath(const char* path)
{
    _stack->addSearchPath(path);
}

void LuaEngine::addLuaLoader(lua_CFunction func)
{
    _stack->addLuaLoader(func);
}

void LuaEngine::removeScriptObjectByObject(Ref* pObj)
{
    _stack->removeScriptObjectByObject(pObj);
    ScriptHandlerMgr::getInstance()->removeObjectAllHandlers(pObj);
}

void LuaEngine::removeScriptHandler(int nHandler)
{
    _stack->removeScriptHandler(nHandler);
}

int LuaEngine::executeString(const char* codes)
{
    return _stack->executeCallback([&]() -> int {
        int ret = _stack->executeString(codes);
        _stack->clean();
        return ret;
    });
}

int LuaEngine::executeScriptFile(const char* filename)
{
    return _stack->executeCallback([&]() -> int {
        int ret = _stack->executeScriptFile(filename);
        _stack->clean();
        return ret;
    });
}

int LuaEngine::executeGlobalFunction(const char* functionName)
{
    return _stack->executeCallback([&]() -> int {
        int ret = _stack->executeGlobalFunction(functionName);
        _stack->clean();
        return ret;
    });
}

int LuaEngine::executeCallFuncActionEvent(CallFunc* pAction, Ref* pTarget /* = NULL*/)
{
    return 0;
}

int LuaEngine::executeEvent(int nHandler,
                            const char* pEventName,
                            Ref* pEventSource /* = NULL*/,
                            const char* pEventSourceClassName /* = NULL*/)
{
    return _stack->executeCallback([&]() -> int {
        _stack->pushString(pEventName);
        if (pEventSource)
        {
            _stack->pushObject(pEventSource, pEventSourceClassName ? pEventSourceClassName : "cc.Ref");
        }
        int ret = _stack->executeFunctionByHandler(nHandler, pEventSource ? 2 : 1);
        _stack->clean();
        return ret;
    });
}

bool LuaEngine::handleAssert(const char* msg)
{
    return _stack->handleAssert(msg);
}

int LuaEngine::reallocateScriptHandler(int nHandler)
{
    return _stack->reallocateScriptHandler(nHandler);
}

int LuaEngine::sendEvent(const ScriptEvent& evt)
{
    return _stack->executeCallback([&]() -> int {
        switch (evt.type)
        {
        case kCallFuncEvent:
            return handleCallFuncActionEvent(evt.data);
        case kCommonEvent:
            return handleCommonEvent(evt.data);
        case kControlEvent:
            return handlerControlEvent(evt.data);
        default:;
        }

        return 0;
    });
}

int LuaEngine::handleCallFuncActionEvent(void* data)
{
    if (NULL == data)
        return 0;

    BasicScriptData* basicScriptData = static_cast<BasicScriptData*>(data);
    if (NULL == basicScriptData->nativeObject)
        return 0;

    int handler = ScriptHandlerMgr::getInstance()->getObjectHandler(basicScriptData->nativeObject,
                                                                    ScriptHandlerMgr::HandlerType::CALLFUNC);

    if (0 == handler)
        return 0;

    Ref* target = static_cast<Ref*>(basicScriptData->value);
    if (NULL != target)
    {
        _stack->pushObject(target, "cc.Node");
    }
    int ret = _stack->executeFunctionByHandler(handler, target ? 1 : 0);
    _stack->clean();
    return ret;
}

int LuaEngine::handleCommonEvent(void* data)
{
    if (NULL == data)
        return 0;

    CommonScriptData* commonInfo = static_cast<CommonScriptData*>(data);
    if (0 == commonInfo->handler)
        return 0;

    _stack->pushString(commonInfo->eventName);
    if (NULL != commonInfo->eventSource)
    {
        if (strlen(commonInfo->eventSourceClassName) > 0)
        {
            _stack->pushObject(commonInfo->eventSource, commonInfo->eventSourceClassName);
        }
        else
        {
            _stack->pushObject(commonInfo->eventSource, "cc.Ref");
        }
    }
    int ret = _stack->executeFunctionByHandler(commonInfo->handler, commonInfo->eventSource ? 2 : 1);
    _stack->clean();
    return ret;
}

int LuaEngine::handlerControlEvent(void* data)
{
    if (NULL == data)
        return 0;

    BasicScriptData* basicScriptData = static_cast<BasicScriptData*>(data);
    if (NULL == basicScriptData->nativeObject)
        return 0;

    int controlEvents = *((int*)(basicScriptData->value));

    int handler = 0;
    int ret     = 0;

    for (int i = 0; i < kControlEventTotalNumber; i++)
    {
        if ((controlEvents & (1 << i)))
        {
            ScriptHandlerMgr::HandlerType controlHandler =
                ScriptHandlerMgr::HandlerType((int)ScriptHandlerMgr::HandlerType::CONTROL_TOUCH_DOWN + i);
            handler = ScriptHandlerMgr::getInstance()->getObjectHandler(basicScriptData->nativeObject, controlHandler);

            if (0 != handler)
            {
                _stack->pushObject((Ref*)basicScriptData->nativeObject, "cc.Ref");
                _stack->pushInt(controlEvents);
                ret = _stack->executeFunctionByHandler(handler, 2);
                _stack->clean();
            }
        }
    }

    return ret;
}

int LuaEngine::handleEvenCustom(void* data)
{
    if (nullptr == data)
        return 0;

    BasicScriptData* basicData = static_cast<BasicScriptData*>(data);
    if (NULL == basicData->nativeObject || nullptr == basicData->value)
        return 0;

    EventCustom* eventCustom = static_cast<EventCustom*>(basicData->value);
    int handler              = ScriptHandlerMgr::getInstance()->getObjectHandler((void*)basicData->nativeObject,
                                                                                 ScriptHandlerMgr::HandlerType::EVENT_CUSTIOM);

    if (0 == handler)
        return 0;

    lua_State* L = _stack->getLuaState();
    toluafix_pushusertype_ccobject(L, eventCustom->getScriptObjectID(), &(eventCustom->getScriptIdentity().luaID), (void*)(eventCustom), "cc.EventCustom");
    int ret = _stack->executeFunctionByHandler(handler, 1);
    _stack->clean();

    return ret;
}

int LuaEngine::handleEvent(ScriptHandlerMgr::HandlerType type, void* data)
{
    return _stack->executeCallback([&]() -> int {
        switch (type)
        {
        case ScriptHandlerMgr::HandlerType::SCROLLVIEW_SCROLL:
        case ScriptHandlerMgr::HandlerType::SCROLLVIEW_ZOOM:
        case ScriptHandlerMgr::HandlerType::TABLECELL_TOUCHED:
        case ScriptHandlerMgr::HandlerType::TABLECELL_HIGHLIGHT:
        case ScriptHandlerMgr::HandlerType::TABLECELL_UNHIGHLIGHT:
        case ScriptHandlerMgr::HandlerType::TABLECELL_WILL_RECYCLE:
        {
            return handleTableViewEvent(type, data);
        }
        break;
        case ScriptHandlerMgr::HandlerType::ASSETSMANAGER_PROGRESS:
        case ScriptHandlerMgr::HandlerType::ASSETSMANAGER_ERROR:
        case ScriptHandlerMgr::HandlerType::ASSETSMANAGER_SUCCESS:
        {
            return handleAssetsManagerEvent(type, data);
        }
        break;
        case ScriptHandlerMgr::HandlerType::EVENT_CUSTIOM:
        {
            return handleEvenCustom(data);
        }
        break;
        default:
            break;
        }

        return 0;
    });
}

int LuaEngine::handleEvent(ScriptHandlerMgr::HandlerType type,
                           void* data,
                           int numResults,
                           const std::function<void(lua_State*, int)>& func)
{
    // Own the result converter before entering the protected frame. The Lua
    // handler (or the converter itself) may destroy its original C++ owner.
    return _stack->executeCallback([&, func]() -> int {
        switch (type)
        {
        case ScriptHandlerMgr::HandlerType::TABLECELL_SIZE_FOR_INDEX:
        case ScriptHandlerMgr::HandlerType::TABLECELL_AT_INDEX:
        case ScriptHandlerMgr::HandlerType::TABLEVIEW_NUMS_OF_CELLS:
        {
            return handleTableViewEvent(type, data, numResults, func);
        }
        break;
        default:
            break;
        }

        return 0;
    });
}

int LuaEngine::handleTableViewEvent(ScriptHandlerMgr::HandlerType type, void* data)
{
    if (nullptr == data)
        return 0;

    BasicScriptData* eventData = static_cast<BasicScriptData*>(data);
    if (nullptr == eventData->nativeObject || nullptr == eventData->value)
        return 0;

    LuaTableViewEventData* tableViewData = static_cast<LuaTableViewEventData*>(eventData->value);
    int handler = ScriptHandlerMgr::getInstance()->getObjectHandler((void*)eventData->nativeObject, type);

    if (0 == handler)
        return 0;

    Ref* obj = static_cast<Ref*>(eventData->nativeObject);
    if (nullptr == obj)
        return 0;

    int ret = 0;
    switch (type)
    {
    case ScriptHandlerMgr::HandlerType::SCROLLVIEW_SCROLL:
    case ScriptHandlerMgr::HandlerType::SCROLLVIEW_ZOOM:
    {
        toluafix_pushusertype_ccobject(_stack->getLuaState(), obj->getScriptObjectID(), &(obj->getScriptIdentity().luaID), (void*)(obj), "cc.TableView");
        ret = _stack->executeFunctionByHandler(handler, 1);
    }
    break;
    case ScriptHandlerMgr::HandlerType::TABLECELL_TOUCHED:
    case ScriptHandlerMgr::HandlerType::TABLECELL_HIGHLIGHT:
    case ScriptHandlerMgr::HandlerType::TABLECELL_UNHIGHLIGHT:
    case ScriptHandlerMgr::HandlerType::TABLECELL_WILL_RECYCLE:
    {
        Ref* cellObject = static_cast<Ref*>(tableViewData->value);
        if (nullptr == cellObject)
        {
            break;
        }
        toluafix_pushusertype_ccobject(_stack->getLuaState(), obj->getScriptObjectID(), &(obj->getScriptIdentity().luaID), (void*)(obj), "cc.TableView");
        toluafix_pushusertype_ccobject(_stack->getLuaState(), cellObject->getScriptObjectID(), &(cellObject->getScriptIdentity().luaID),
                                       (void*)(cellObject), "cc.TableViewCell");
        ret = _stack->executeFunctionByHandler(handler, 2);
    }
    break;
    default:
        break;
    }

    return ret;
}

int LuaEngine::handleTableViewEvent(ScriptHandlerMgr::HandlerType handlerType,
                                    void* data,
                                    int numResults,
                                    const std::function<void(lua_State*, int)>& func)
{
    if (nullptr == data || numResults <= 0)
        return 0;

    BasicScriptData* eventData = static_cast<BasicScriptData*>(data);
    if (nullptr == eventData->nativeObject || nullptr == eventData->value)
        return 0;

    LuaTableViewEventData* tableViewData = static_cast<LuaTableViewEventData*>(eventData->value);
    int handler = ScriptHandlerMgr::getInstance()->getObjectHandler((void*)eventData->nativeObject, handlerType);

    if (0 == handler)
        return 0;

    Ref* obj = static_cast<Ref*>(eventData->nativeObject);
    if (nullptr == obj)
        return 0;

    int ret = 0;
    switch (handlerType)
    {
    case ScriptHandlerMgr::HandlerType::TABLECELL_SIZE_FOR_INDEX:
    {
        toluafix_pushusertype_ccobject(_stack->getLuaState(), obj->getScriptObjectID(), &(obj->getScriptIdentity().luaID), (void*)(obj), "cc.TableView");
        _stack->pushLong(*((ssize_t*)tableViewData->value));
        ret = _stack->executeFunction(handler, 2, 2, func);
    }
    break;
    case ScriptHandlerMgr::HandlerType::TABLECELL_AT_INDEX:
    {
        toluafix_pushusertype_ccobject(_stack->getLuaState(), obj->getScriptObjectID(), &(obj->getScriptIdentity().luaID), (void*)(obj), "cc.TableView");
        _stack->pushLong(*((ssize_t*)tableViewData->value));
        ret = _stack->executeFunction(handler, 2, 1, func);
    }
    break;
    case ScriptHandlerMgr::HandlerType::TABLEVIEW_NUMS_OF_CELLS:
    {
        toluafix_pushusertype_ccobject(_stack->getLuaState(), obj->getScriptObjectID(), &(obj->getScriptIdentity().luaID), (void*)(obj), "cc.TableView");
        ret = _stack->executeFunction(handler, 1, 1, func);
    }
    break;
    default:
        break;
    }

    return ret;
}

int LuaEngine::handleAssetsManagerEvent(ScriptHandlerMgr::HandlerType type, void* data)
{
    if (nullptr == data)
        return 0;

    BasicScriptData* eventData = static_cast<BasicScriptData*>(data);
    if (nullptr == eventData->nativeObject || nullptr == eventData->value)
        return 0;

    LuaAssetsManagerEventData* assetsManagerData = static_cast<LuaAssetsManagerEventData*>(eventData->value);

    int handler = ScriptHandlerMgr::getInstance()->getObjectHandler((void*)eventData->nativeObject, type);

    if (0 == handler)
        return 0;

    int ret = 0;
    switch (type)
    {
    case ScriptHandlerMgr::HandlerType::ASSETSMANAGER_PROGRESS:
    case ScriptHandlerMgr::HandlerType::ASSETSMANAGER_ERROR:
    {
        _stack->pushInt(assetsManagerData->value);
        ret = _stack->executeFunctionByHandler(handler, 1);
    }
    break;

    case ScriptHandlerMgr::HandlerType::ASSETSMANAGER_SUCCESS:
    {
        ret = _stack->executeFunctionByHandler(handler, 0);
    }
    break;

    default:
        break;
    }

    return ret;
}

int LuaEngine::reload(const char* moduleFileName)
{
    return _stack->executeCallback([&]() -> int {
        return _stack->reload(moduleFileName);
    });
}

NS_CC_END
