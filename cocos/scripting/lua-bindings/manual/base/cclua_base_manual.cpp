/****************************************************************************
 Copyright (c) 2013-2016 Chukong Technologies Inc.
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
 Copyright (c) 2021-2022 Bytedance Inc.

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
#include "scripting/lua-bindings/manual/base/cclua_base_manual.hpp"
#include "scripting/lua-bindings/manual/tolua_fix.h"
#include "scripting/lua-bindings/manual/LuaBasicConversions.h"
#include "lua_conversion/lua_conversion.hpp"
#include "scripting/lua-bindings/manual/LuaValue.h"
#include "scripting/lua-bindings/manual/LuaEngine.h"
#if defined(_MSC_VER) || defined(__MINGW32__)
    #include <WS2tcpip.h>
#else
    #include <sys/socket.h>
#endif

#include "2d/ActionCamera.h"
#include "2d/ActionCatmullRom.h"
#include "2d/ActionGrid.h"
#include "2d/ActionInterval.h"
#include "2d/AtlasNode.h"
#include "2d/Camera.h"
#include "2d/Menu.h"
#include "2d/MenuItem.h"
#include "2d/MotionStreak.h"
#include "2d/ParticleBatchNode.h"
#include "2d/ParticleSystem.h"
#include "2d/Scene.h"
#include "2d/SpriteBatchNode.h"
#include "2d/FastTMXLayer.h"
#include "2d/FastTMXTiledMap.h"
#include "2d/RenderTexture.h"
#include "base/EventDispatcher.h"
#include "base/EventListenerKeyboard.h"
#include "base/EventListenerMouse.h"
#include "base/EventListenerTouch.h"
#include "base/Properties.h"
#include "base/Scheduler.h"
#include "base/UserDefault.h"
#include "base/ccUtils.h"
#include "platform/Application.h"
#include "platform/Device.h"
#include "platform/FileUtils.h"
#include "platform/RenderView.h"
#include "renderer/TextureCache.h"
#include "renderer/ccShaders.h"

void LuaNode::draw(cc::Renderer* renderer, const cc::Mat4& transform, uint32_t flags)
{
    LuaEngine::getInstance()->getLuaStack()->executeCallback([&]() -> int {
        int handler =
            ScriptHandlerMgr::getInstance()->getObjectHandler((void*)this, ScriptHandlerMgr::HandlerType::LUANODE_DRAW);
        if (0 != handler)
        {
            LuaStack* stack = LuaEngine::getInstance()->getLuaStack();
            auto* L         = stack->getLuaState();

            lua_newtable(L);
            for (int i = 0; i < 16; i++)
            {
                stack->pushFloat(transform.m[i]);
                lua_rawseti(L, -2, i + 1);
            }

            stack->pushFloat(_globalZOrder);
            stack->executeFunctionByHandler(handler, 2);
            stack->clean();
        }
        return 0;
    });
}

static void tolua_reg_LuaNode_type(lua_State* tolua_S)
{
    tolua_usertype(tolua_S, "cc.LuaNode");
}

static int tolua_collect_LuaNode(lua_State* tolua_S)
{
    LuaNode* self = (LuaNode*)tolua_tousertype(tolua_S, 1, 0);
    Mtolua_delete(self);
    return 0;
}

#ifndef TOLUA_DISABLE_tolua_cocos_LuaNode_create00
static int tolua_cocos_LuaNode_create00(lua_State* tolua_S)
{
    #ifndef TOLUA_RELEASE
    tolua_Error tolua_err;
    if (!tolua_isusertable(tolua_S, 1, "cc.LuaNode", 0, &tolua_err) || !tolua_isnoobj(tolua_S, 2, &tolua_err))
        goto tolua_lerror;
    else
    #endif
    {
        auto luaNode = cc::IntrusivePtr{new LuaNode()};
        int nID     = (int)luaNode->getScriptObjectID();
        int* pLuaID = &luaNode->getScriptIdentity().luaID;
        auto* raw = cc::transferToAutoreleasePool(std::move(luaNode));
        toluafix_pushusertype_ccobject(tolua_S, nID, pLuaID, (void*)raw, "cc.LuaNode");
    }
    return 1;
    #ifndef TOLUA_RELEASE
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'create'.", &tolua_err);
    return 0;
    #endif
}
#endif

static int tolua_cocos_LuaNode_registerScriptDrawHandler00(lua_State* tolua_S)
{
#ifndef TOLUA_RELEASE
    tolua_Error tolua_err;
    if (!tolua_isusertype(tolua_S, 1, "cc.LuaNode", 0, &tolua_err) ||
        (tolua_isvaluenil(tolua_S, 2, &tolua_err) || !toluafix_isfunction(tolua_S, 2, "LUA_FUNCTION", 0, &tolua_err)) ||
        !tolua_isnoobj(tolua_S, 3, &tolua_err))
        goto tolua_lerror;
    else
#endif
    {
        LuaNode* luaNode     = (LuaNode*)tolua_tousertype(tolua_S, 1, 0);
        LUA_FUNCTION handler = (toluafix_ref_function(tolua_S, 2, 0));
        ScriptHandlerMgr::getInstance()->addObjectHandler((void*)luaNode, handler,
                                                          ScriptHandlerMgr::HandlerType::LUANODE_DRAW);
    }
    return 0;
#ifndef TOLUA_RELEASE
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'registerScriptDrawHandler'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_LuaNode_unregisterScriptDrawHandler00(lua_State* tolua_S)
{
#ifndef TOLUA_RELEASE
    tolua_Error tolua_err;
    if (!tolua_isusertype(tolua_S, 1, "cc.LuaNode", 0, &tolua_err) || !tolua_isnoobj(tolua_S, 2, &tolua_err))
        goto tolua_lerror;
    else
#endif
    {
        LuaNode* luaNode = (LuaNode*)tolua_tousertype(tolua_S, 1, 0);
        ScriptHandlerMgr::getInstance()->removeObjectHandler((void*)luaNode,
                                                             ScriptHandlerMgr::HandlerType::LUANODE_DRAW);
    }
    return 0;
#ifndef TOLUA_RELEASE
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'unregisterScriptDrawhandler'.", &tolua_err);
    return 0;
#endif
}

TOLUA_API int tolua_luanode_open(lua_State* tolua_S)
{
    tolua_open(tolua_S);
    tolua_reg_LuaNode_type(tolua_S);
    tolua_module(tolua_S, "cc", 0);
    tolua_beginmodule(tolua_S, "cc");
    tolua_cclass(tolua_S, "LuaNode", "cc.LuaNode", "cc.Node", tolua_collect_LuaNode);
    tolua_beginmodule(tolua_S, "LuaNode");
    tolua_function(tolua_S, "create", tolua_cocos_LuaNode_create00);
    tolua_endmodule(tolua_S);
    tolua_endmodule(tolua_S);
    return 1;
}

int register_luanode_manual(lua_State* tolua_S)
{
    if (nullptr == tolua_S)
        return 0;

    lua_pushstring(tolua_S, "cc.LuaNode");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "registerScriptDrawHandler");
        lua_pushcfunction(tolua_S, tolua_cocos_LuaNode_registerScriptDrawHandler00);
        lua_rawset(tolua_S, -3);
        lua_pushstring(tolua_S, "unregisterScriptDrawHandler");
        lua_pushcfunction(tolua_S, tolua_cocos_LuaNode_unregisterScriptDrawHandler00);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
    return 1;
}

// Shape the existing variadic Lua factories into one shared container input.
static void pack_factory_arguments(lua_State* L, int argc)
{
    lua_createtable(L, argc, 0);
    for (int i = 0; i < argc; ++i)
    {
        lua_pushvalue(L, i + 2);
        lua_rawseti(L, -2, i + 1);
    }
    lua_replace(L, 2);
    lua_settop(L, 2);
}

static int tolua_cocos_Menu_create(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.Menu", "cc.Menu:create");
    LUA_TRY_INVOKE_R(0, []() { return cc::Menu::create(); });
    if (argc > 0)
    {
        pack_factory_arguments(lua_S, argc);
        LUA_TRY_INVOKE_R(argc, [](const cc::Vector<cc::MenuItem*>& items) {
            return cc::Menu::createWithArray(items);
        });
    }
    LUA_SINVOKE_FOOTER("at least 1");
}

static int tocclua_Menu_alignItemsInRows(lua_State* tolua_S)
{
    if (nullptr == tolua_S)
        return 0;

    int argc   = 0;
    Menu* self = nullptr;

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
    if (!tolua_isusertype(tolua_S, 1, "cc.Menu", 0, &tolua_err))
        goto tolua_lerror;
#endif

    self = static_cast<Menu*>(tolua_tousertype(tolua_S, 1, 0));
#if CC_DEBUG >= 1
    if (nullptr == self)
    {
        tolua_error(tolua_S, "invalid 'self' in function 'cclua_Menu_alignItemsInRows'\n", nullptr);
        return 0;
    }
#endif

    argc = lua_gettop(tolua_S) - 1;
    if (argc > 0)
    {
        ValueVector items;
        if (luavals_variadic_to_ccvaluevector(tolua_S, argc, &items))
        {
            self->alignItemsInRowsWithArray(items);
        }
        return 0;
    }

    luaL_error(tolua_S,
               "'alignItemsInRows' has wrong number of arguments in tocclua_Menu_alignItemsInRows: %d, was "
               "expecting %d\n",
               argc, 1);
    return 0;

#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'alignItemsInRows'.\n", &tolua_err);
#endif
    return 0;
}

static int tocclua_Menu_alignItemsInColumns(lua_State* tolua_S)
{

    if (nullptr == tolua_S)
        return 0;

    int argc   = 0;
    Menu* self = nullptr;

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
    if (!tolua_isusertype(tolua_S, 1, "cc.Menu", 0, &tolua_err))
        goto tolua_lerror;
#endif

    self = static_cast<Menu*>(tolua_tousertype(tolua_S, 1, 0));
#if CC_DEBUG >= 1
    if (nullptr == self)
    {
        tolua_error(tolua_S, "invalid 'self' in function 'tocclua_Menu_alignItemsInColumns'\n", nullptr);
        return 0;
    }
#endif

    argc = lua_gettop(tolua_S) - 1;
    if (argc > 0)
    {
        ValueVector items;
        if (luavals_variadic_to_ccvaluevector(tolua_S, argc, &items))
        {
            self->alignItemsInColumnsWithArray(items);
        }
        return 0;
    }

    luaL_error(tolua_S,
               "'alignItemsInColumns' has wrong number of arguments in tocclua_Menu_alignItemsInColumns: %d, "
               "was expecting %d\n",
               argc, 1);
    return 0;

#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'tocclua_Menu_alignItemsInColumns'.\n", &tolua_err);
#endif
    return 0;
}

static int tolua_cocos_MenuItemToggle_create(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.MenuItemToggle", "cc.MenuItemToggle:create");
    if (argc > 0)
    {
        pack_factory_arguments(lua_S, argc);
        LUA_TRY_INVOKE_R(argc, [](const cc::Vector<cc::MenuItem*>& items) {
            auto menu = cc::MenuItemToggle::create();
            for (auto* item : items)
                menu->addSubItem(item);
            menu->setSelectedIndex(0);
            return menu;
        });
    }
    LUA_SINVOKE_FOOTER("at least 1");
}

static int tolua_cocos_Sequence_create(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.Sequence", "cc.Sequence:create");
    if (argc > 0)
    {
        if (!(argc == 1 && lua_istable(lua_S, 2)))
            pack_factory_arguments(lua_S, argc);
        LUA_TRY_INVOKE_R(argc, [](const cc::Vector<cc::FiniteTimeAction*>& items) {
            return cc::Sequence::create(items);
        });
    }
    LUA_SINVOKE_FOOTER("at least 1");
}

// The data table remains a Lua upvalue, so copies of the owned callback keep
// its identity until the final action/clone releases the callable.
static int callfunc_with_data(lua_State* L)
{
    lua_pushvalue(L, lua_upvalueindex(1));
    lua_pushvalue(L, 1);
    lua_pushvalue(L, lua_upvalueindex(2));
    lua_call(L, 2, 0);
    return 0;
}

static int tolua_cocos_CallFunc_create(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.CallFunc", "cc.CallFunc:create");
    if (argc == 1 || argc == 2)
    {
        if (!lua_isfunction(lua_S, 2))
            arg_cur = 1;
        else if (argc == 2 && !lua_istable(lua_S, 3))
            arg_cur = 2;
        else
        {
            if (argc == 2)
            {
                lua_pushvalue(lua_S, 2);
                lua_pushvalue(lua_S, 3);
                lua_pushcclosure(lua_S, callfunc_with_data, 2);
                lua_replace(lua_S, 2);
                lua_settop(lua_S, 2);
            }
            LUA_TRY_INVOKE_R(1, [](std::function<void(cc::Node*)> callback) -> cc::IntrusivePtr<cc::CallFunc> {
                return cc::LuaCallFunc::create(callback);
            });
            LUA_TRY_INVOKE_R(2, [](std::function<void(cc::Node*)> callback) -> cc::IntrusivePtr<cc::CallFunc> {
                return cc::LuaCallFunc::create(callback);
            });
        }
    }
    LUA_SINVOKE_FOOTER("1,2");
}

static int tolua_cocos_Spawn_create(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.Spawn", "cc.Spawn:create");
    if (argc > 0)
    {
        if (!(argc == 1 && lua_istable(lua_S, 2)))
            pack_factory_arguments(lua_S, argc);
        LUA_TRY_INVOKE_R(argc, [](const cc::Vector<cc::FiniteTimeAction*>& items) {
            return cc::Spawn::create(items);
        });
    }
    LUA_SINVOKE_FOOTER("at least 1");
}

// Native spline factories consume a PointArray; Lua keeps its array input.
static cc::PointArray* make_control_points(const std::vector<cc::Vec2>& values)
{
    auto points = cc::PointArray::create(values.size());
    if (points)
        for (const auto& value : values)
            points->addControlPoint(value);
    return points;
}

static int lua_cocos_CardinalSplineBy_create(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.CardinalSplineBy", "cc.CardinalSplineBy:create");
    if (argc == 3 && lua_istable(lua_S, 3) && lua_objlen(lua_S, 3) == 0)
        arg_cur = 2;
    else
    {
        LUA_TRY_INVOKE_R(3, [](float duration, const std::vector<cc::Vec2>& values, float tension) {
            return cc::CardinalSplineBy::create(duration, make_control_points(values), tension);
        });
    }
    LUA_SINVOKE_FOOTER("3");
}

static int tolua_cocos_CatmullRomBy_create(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.CatmullRomBy", "cc.CatmullRomBy:create");
    if (argc == 2 && lua_istable(lua_S, 3) && lua_objlen(lua_S, 3) == 0)
        arg_cur = 2;
    else
    {
        LUA_TRY_INVOKE_R(2, [](float duration, const std::vector<cc::Vec2>& values) {
            return cc::CatmullRomBy::create(duration, make_control_points(values));
        });
    }
    LUA_SINVOKE_FOOTER("2");
}

static int tolua_cocos_CatmullRomTo_create(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.CatmullRomTo", "cc.CatmullRomTo:create");
    if (argc == 2 && lua_istable(lua_S, 3) && lua_objlen(lua_S, 3) == 0)
        arg_cur = 2;
    else
    {
        LUA_TRY_INVOKE_R(2, [](float duration, const std::vector<cc::Vec2>& values) {
            return cc::CatmullRomTo::create(duration, make_control_points(values));
        });
    }
    LUA_SINVOKE_FOOTER("2");
}

static int tocclua_DrawNode_drawPolygon(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.DrawNode", "cc.DrawNode:drawPolygon");
    if (argc == 5)
    {
        bool bounds = false;
        int results = 0;
        ok = lua::invoke_binding<false, true>(lua_S, arg_cur,
            [&](cc::DrawNode* node, const std::vector<cc::Vec2>& points,
                int count, const cc::Color4F& fill, float border, const cc::Color4F& color) {
                bounds = count > 0 && static_cast<size_t>(count) <= points.size();
                if (bounds) node->drawPolygon(points.data(), count, fill, border, color);
            }, results);
        if (ok && bounds) { lua_settop(lua_S, 1); return 1; }
        if (ok) arg_cur = 2;
    }
    LUA_INVOKE_FOOTER("5");
}

static int tocclua_DrawNode_drawSolidPoly(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.DrawNode", "cc.DrawNode:drawSolidPoly");
    if (argc == 3)
    {
        bool bounds = false;
        int results = 0;
        ok = lua::invoke_binding<false, true>(lua_S, arg_cur,
            [&](cc::DrawNode* node, const std::vector<cc::Vec2>& points,
                unsigned int count, const cc::Color4F& color) {
                bounds = count > 0 && static_cast<size_t>(count) <= points.size();
                if (bounds) node->drawSolidPoly(points.data(), count, color);
            }, results);
        if (ok && bounds) { lua_settop(lua_S, 1); return 1; }
        if (ok) arg_cur = 2;
    }
    LUA_INVOKE_FOOTER("3");
}

static int tocclua_DrawNode_drawPoly(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.DrawNode", "cc.DrawNode:drawPoly");
    if (argc == 4)
    {
        bool bounds = false;
        int results = 0;
        ok = lua::invoke_binding<false, true>(lua_S, arg_cur,
            [&](cc::DrawNode* node, const std::vector<cc::Vec2>& points,
                unsigned int count, bool close, const cc::Color4F& color) {
                bounds = count > 0 && static_cast<size_t>(count) <= points.size();
                if (bounds) node->drawPoly(points.data(), count, close, color);
            }, results);
        if (ok && bounds) { lua_settop(lua_S, 1); return 1; }
        if (ok) arg_cur = 2;
    }
    LUA_INVOKE_FOOTER("4");
}

static int tocclua_DrawNode_drawCardinalSpline(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.DrawNode", "cc.DrawNode:drawCardinalSpline");
    if (argc == 4 && lua_istable(lua_S, 2) && lua_objlen(lua_S, 2) == 0)
        arg_cur = 1;
    else
    {
        LUA_TRY_INVOKE(4, [](cc::DrawNode* node, const std::vector<cc::Vec2>& values, float tension, unsigned int segments, const cc::Color4F& color) {
            node->drawCardinalSpline(make_control_points(values), tension, segments, color);
        });
    }
    LUA_INVOKE_FOOTER("4");
}

static int tocclua_DrawNode_drawCatmullRom(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.DrawNode", "cc.DrawNode:drawCatmullRom");
    if (argc == 3 && lua_istable(lua_S, 2) && lua_objlen(lua_S, 2) == 0)
        arg_cur = 1;
    else
    {
        LUA_TRY_INVOKE(3, [](cc::DrawNode* node, const std::vector<cc::Vec2>& values, unsigned int segments, const cc::Color4F& color) {
            node->drawCatmullRom(make_control_points(values), segments, color);
        });
    }
    LUA_INVOKE_FOOTER("3");
}

static int tocclua_DrawNode_drawPoints(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.DrawNode", "cc.DrawNode:drawPoints");
    bool bounds = false;
    int results = 0;
    if (argc == 3)
        ok = lua::invoke_binding<false, true>(lua_S, arg_cur,
            [&](cc::DrawNode* node, const std::vector<cc::Vec2>& points,
                unsigned int count, const cc::Color4F& color) {
                bounds = count > 0 && count <= points.size();
                if (bounds) node->drawPoints(points.data(), count, color);
            }, results);
    else if (argc == 4)
        ok = lua::invoke_binding<false, true>(lua_S, arg_cur,
            [&](cc::DrawNode* node, const std::vector<cc::Vec2>& points,
                unsigned int count, float size, const cc::Color4F& color) {
                bounds = count > 0 && count <= points.size();
                if (bounds) node->drawPoints(points.data(), count, size, color);
            }, results);
    if (ok && bounds) { lua_settop(lua_S, 1); return 1; }
    if (ok) arg_cur = 2;
    LUA_INVOKE_FOOTER("3,4");
}

static int tocclua_LayerMultiplex_create(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.LayerMultiplex", "cc.LayerMultiplex:create");
    if (argc > 0)
    {
        pack_factory_arguments(lua_S, argc);
        LUA_TRY_INVOKE_R(argc, [](const cc::Vector<cc::Node*>& items) {
            return cc::LayerMultiplex::createWithArray(items);
        });
    }
    LUA_SINVOKE_FOOTER("at least 1");
}

static int tocclua_FileUtils_getDataFromFile(lua_State* tolua_S)
{
    if (nullptr == tolua_S)
        return 0;

    int argc        = 0;
    FileUtils* self = nullptr;
    bool ok         = true;

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
    if (!tolua_isusertype(tolua_S, 1, "cc.FileUtils", 0, &tolua_err))
        goto tolua_lerror;
#endif

    self = static_cast<FileUtils*>(tolua_tousertype(tolua_S, 1, 0));

#if CC_DEBUG >= 1
    if (nullptr == self)
    {
        tolua_error(tolua_S, "invalid 'self' in function 'tocclua_FileUtils_getDataFromFile'\n", nullptr);
        return 0;
    }
#endif

    argc = lua_gettop(tolua_S) - 1;

    if (1 == argc)
    {
        const char* arg0;
        std::string arg0_tmp;
        ok &= lua::luaval_to_native(tolua_S, 2, &arg0_tmp, "cc.FileUtils:getDataFromFile");
        arg0 = arg0_tmp.c_str();
        if (ok)
        {
            auto data = FileUtils::getInstance()->getDataFromFile(arg0);
            if (!data.isNull())
                lua_pushlstring(tolua_S, reinterpret_cast<const char*>(data.getBytes()),
                                static_cast<size_t>(data.getSize()));

            return 1;
        }
    }

    luaL_error(tolua_S, "%s has wrong number of arguments: %d, was expecting %d\n", "cc.FileUtils:getDataFromFile",
               argc, 1);
    return 0;

#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'tocclua_FileUtils_getDataFromFile'.", &tolua_err);
    return 0;
#endif
}



static void extendMenuItemToggle(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.MenuItemToggle");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "create");
        lua_pushcfunction(tolua_S, tolua_cocos_MenuItemToggle_create);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static void extendMenu(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.Menu");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "create");
        lua_pushcfunction(tolua_S, tolua_cocos_Menu_create);
        lua_rawset(tolua_S, -3);
        lua_pushstring(tolua_S, "alignItemsInRows");
        lua_pushcfunction(tolua_S, tocclua_Menu_alignItemsInRows);
        lua_rawset(tolua_S, -3);
        lua_pushstring(tolua_S, "alignItemsInColumns");
        lua_pushcfunction(tolua_S, tocclua_Menu_alignItemsInColumns);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static void extendSequence(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.Sequence");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "create");
        lua_pushcfunction(tolua_S, tolua_cocos_Sequence_create);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static void extendCallFunc(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.CallFunc");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "create");
        lua_pushcfunction(tolua_S, tolua_cocos_CallFunc_create);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static void extendSpawn(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.Spawn");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "create");
        lua_pushcfunction(tolua_S, tolua_cocos_Spawn_create);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static void extendCardinalSplineBy(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.CardinalSplineBy");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "create");
        lua_pushcfunction(tolua_S, lua_cocos_CardinalSplineBy_create);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static void extendCatmullRomBy(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.CatmullRomBy");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "create");
        lua_pushcfunction(tolua_S, tolua_cocos_CatmullRomBy_create);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static void extendCatmullRomTo(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.CatmullRomTo");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "create");
        lua_pushcfunction(tolua_S, tolua_cocos_CatmullRomTo_create);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static void extendDrawNode(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.DrawNode");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "drawPolygon");
        lua_pushcfunction(tolua_S, tocclua_DrawNode_drawPolygon);
        lua_rawset(tolua_S, -3);

        lua_pushstring(tolua_S, "drawSolidPoly");
        lua_pushcfunction(tolua_S, tocclua_DrawNode_drawSolidPoly);
        lua_rawset(tolua_S, -3);

        lua_pushstring(tolua_S, "drawPoly");
        lua_pushcfunction(tolua_S, tocclua_DrawNode_drawPoly);
        lua_rawset(tolua_S, -3);

        lua_pushstring(tolua_S, "drawCardinalSpline");
        lua_pushcfunction(tolua_S, tocclua_DrawNode_drawCardinalSpline);
        lua_rawset(tolua_S, -3);

        lua_pushstring(tolua_S, "drawCatmullRom");
        lua_pushcfunction(tolua_S, tocclua_DrawNode_drawCatmullRom);
        lua_rawset(tolua_S, -3);

        lua_pushstring(tolua_S, "drawPoints");
        lua_pushcfunction(tolua_S, tocclua_DrawNode_drawPoints);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static void extendLayerMultiplex(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.LayerMultiplex");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "create");
        lua_pushcfunction(tolua_S, tocclua_LayerMultiplex_create);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static void extendFileUtils(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.FileUtils");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        lua_pushstring(tolua_S, "getDataFromFile");
        lua_pushcfunction(tolua_S, tocclua_FileUtils_getDataFromFile);
        lua_rawset(tolua_S, -3);
    }
    lua_pop(tolua_S, 1);
}

static int tocclua_EventDispatcher_dispatchKeyboardEvent(lua_State* L)
{
    tolua_Error error;
    if (lua_gettop(L) != 3 || !tolua_isusertype(L, 1, "cc.EventDispatcher", 0, &error))
        return luaL_error(L, "expected cc.EventDispatcher:dispatchKeyboardEvent(keyCode, isPressed)");

    auto* dispatcher = static_cast<EventDispatcher*>(tolua_tousertype(L, 1, nullptr));
    if (!dispatcher)
        return luaL_error(L, "invalid cc.EventDispatcher");
    const auto key = luaL_checkinteger(L, 2);
    luaL_checktype(L, 3, LUA_TBOOLEAN);

    // Match native input. The event lives only for this synchronous dispatch.
    EventKeyboard event(static_cast<EventKeyboard::KeyCode>(key), lua_toboolean(L, 3) != 0);
    dispatcher->dispatchEvent(&event);
    return 0;
}

static void extendEventDispatcher(lua_State* L)
{
    lua_getfield(L, LUA_REGISTRYINDEX, "cc.EventDispatcher");
    if (lua_istable(L, -1))
        tolua_function(L, "dispatchKeyboardEvent", tocclua_EventDispatcher_dispatchKeyboardEvent);
    lua_pop(L, 1);
}

static int cclua_Console_send(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.Console", "cc.Console:send");
    LUA_TRY_INVOKE(2, [](cc::Console*, int descriptor, const std::string& data) {
        ::send(descriptor, data.data(), data.size(), 0);
    });
    LUA_INVOKE_FOOTER("2");
}

static int cclua_Console_wait(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.Console", "cc.Console:wait");
    LUA_TRY_INVOKE(1, [](cc::Console*, int seconds) {
        std::this_thread::sleep_for(std::chrono::milliseconds(int64_t(seconds) * 1000));
    });
    LUA_INVOKE_FOOTER("1");
}

static int cclua_Console_addCommand(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.Console", "cc.Console:addCommand");
    if (argc == 2 && lua_isnil(lua_S, 3))
        arg_cur = 2;
    else
    {
        LUA_TRY_INVOKE(2, ([](cc::Console* console, const cc::ValueMap& metadata,
            std::function<void(int, std::string_view)> callback) {
            const auto name = metadata.find("name");
            const auto help = metadata.find("help");
            cc::Console::Command command = {
                name != metadata.end() ? name->second.asString() : std::string(),
                help != metadata.end() ? help->second.asString() : std::string(),
                std::move(callback)};
            console->addCommand(command);
        }));
    }
    LUA_INVOKE_FOOTER("2");
}

static void extendConsole(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.Console");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        tolua_function(tolua_S, "wait", cclua_Console_wait);
        tolua_function(tolua_S, "send", cclua_Console_send);
        tolua_function(tolua_S, "addCommand", cclua_Console_addCommand);
    }
    lua_pop(tolua_S, 1);
}

int cclua_TMXLayer_setTiles(lua_State* tolua_S)
{
    int argc                = 0;
    cc::TMXLayer* cobj = nullptr;

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif

#if CC_DEBUG >= 1
    if (!tolua_isusertype(tolua_S, 1, "cc.TMXLayer", 0, &tolua_err))
        goto tolua_lerror;
#endif

    cobj = (cc::TMXLayer*)tolua_tousertype(tolua_S, 1, 0);

#if CC_DEBUG >= 1
    if (!cobj)
    {
        tolua_error(tolua_S, "invalid 'cobj' in function 'cclua_TMXLayer_setTiles'", nullptr);
        return 0;
    }
#endif

    argc = lua_gettop(tolua_S) - 1;
    if (argc == 1)
    {
        uint32_t* arg0 = nullptr;
#if CC_DEBUG >= 1
        if (!tolua_istable(tolua_S, 2, 0, &tolua_err))
            goto tolua_lerror;
#endif

        size_t len = lua_objlen(tolua_S, 2);
        if (len == 0)
        {
            luaL_error(tolua_S, "Table's len equal 0");
            return 0;
        }
        arg0 = new uint32_t[len];
        for (size_t i = 1; i <= len; i++)
        {
            arg0[i - 1] = (uint32_t)tolua_tofieldnumber(tolua_S, 2, i, 0);
        }

        cobj->setTiles(arg0);

        CC_SAFE_DELETE_ARRAY(arg0);
        lua_settop(tolua_S, 1);
        return 1;
    }
    luaL_error(tolua_S, "%s has wrong number of arguments: %d, was expecting %d \n", "cc.TMXLayer:setTiles", argc, 1);
    return 0;

#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'cclua_TMXLayer_setTiles'.", &tolua_err);
#endif

    return 0;
}

static void extendTMXLayer(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.TMXLayer");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        tolua_function(tolua_S, "setTiles", cclua_TMXLayer_setTiles);
    }
    lua_pop(tolua_S, 1);
}

int cclua_Application_isIOS64bit(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.Application", "cc.Application:isIOS64bit");
    const auto platformCheck = [](cc::Application* application) {
#if defined(__LP64__)
        return application->getTargetPlatform() == cc::Application::Platform::iOS;
#else
        return false;
#endif
    };
    LUA_TRY_INVOKE_R(0, platformCheck);
    LUA_INVOKE_FOOTER("0");
}

int cclua_Application_is64BitMobileDevice(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.Application", "cc.Application:is64BitMobileDevice");
    const auto platformCheck = [](cc::Application* application) {
#if defined(__arm64__) || defined(__aarch64__)
        const auto platform = application->getTargetPlatform();
        return platform == cc::Application::Platform::iOS || platform == cc::Application::Platform::Android;
#else
        return false;
#endif
    };
    LUA_TRY_INVOKE_R(0, platformCheck);
    LUA_INVOKE_FOOTER("0");
}

static void extendApplication(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.Application");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        tolua_function(tolua_S, "isIOS64bit", cclua_Application_isIOS64bit);
        tolua_function(tolua_S, "is64BitMobileDevice", cclua_Application_is64BitMobileDevice);
    }
    lua_pop(tolua_S, 1);
}

int cclua_get_PipelineDescriptor_programState(lua_State* tolua_S)
{
    cc::PipelineDescriptor* cobj = nullptr;

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
    if (!tolua_isusertype(tolua_S, 1, "cc.PipelineDescriptor", 0, &tolua_err))
        goto tolua_lerror;
#endif

    cobj = (cc::PipelineDescriptor*)tolua_tousertype(tolua_S, 1, 0);
#if CC_DEBUG >= 1
    if (nullptr == cobj)
    {
        tolua_error(tolua_S, "invalid 'self' in function 'cclua_get_PipelineDescriptor_programState'\n",
                    nullptr);
        return 0;
    }
#endif
    tolua_pushusertype(tolua_S, cobj->programState, "ccb.ProgramState");
    return 1;

#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'cclua_get_PipelineDescriptor_programState'.", &tolua_err);
    return 0;
#endif
}

int cclua_set_PipelineDescriptor_programState(lua_State* tolua_S)
{
    int argc                          = 0;
    cc::PipelineDescriptor* self = nullptr;

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
    if (!tolua_isusertype(tolua_S, 1, "cc.PipelineDescriptor", 0, &tolua_err))
        goto tolua_lerror;
#endif

    self = (cc::PipelineDescriptor*)tolua_tousertype(tolua_S, 1, 0);
#if CC_DEBUG >= 1
    if (nullptr == self)
    {
        tolua_error(tolua_S, "invalid 'self' in function 'cclua_set_PipelineDescriptor_programState'\n",
                    nullptr);
        return 0;
    }
#endif

    argc = lua_gettop(tolua_S) - 1;

    if (1 == argc)
    {
        cc::backend::ProgramState* programState = nullptr;
        luaval_to_object<cc::backend::ProgramState>(tolua_S, 2, "ccb.ProgramState", &programState,
                                                         "cclua_set_PipelineDescriptor_programState");
        self->programState = programState;
        return 0;
    }

    return 0;

#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'cclua_set_PipelineDescriptor_programState'.", &tolua_err);
    return 0;
#endif
}

static void extendPipelineDescriptor(lua_State* tolua_S)
{
    lua_pushstring(tolua_S, "cc.PipelineDescriptor");
    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
    if (lua_istable(tolua_S, -1))
    {
        tolua_variable(tolua_S, "programState", cclua_get_PipelineDescriptor_programState,
                       cclua_set_PipelineDescriptor_programState);
    }
    lua_pop(tolua_S, 1);
}

//extern int cclua_Director_setStatsDisplay(lua_State* tolua_S);
//static void extendDirector(lua_State* tolua_S)
//{
//    lua_pushstring(tolua_S, "cc.Director");
//    lua_rawget(tolua_S, LUA_REGISTRYINDEX);
//    if (lua_istable(tolua_S, -1))
//    {
//        lua_pushstring(tolua_S, "setDisplayStats");
//        lua_pushcfunction(tolua_S, cclua_Director_setStatsDisplay);
//        lua_rawset(tolua_S, -3);
//    }
//    lua_pop(tolua_S, 1);
//}

int register_all_cc_manual(lua_State* tolua_S)
{
    if (NULL == tolua_S)
        return 0;

    extendMenuItemToggle(tolua_S);
    extendMenu(tolua_S);
    extendSequence(tolua_S);
    extendCallFunc(tolua_S);
    extendSpawn(tolua_S);
    extendCardinalSplineBy(tolua_S);
    extendCatmullRomBy(tolua_S);
    extendCatmullRomTo(tolua_S);
    extendDrawNode(tolua_S);
    extendLayerMultiplex(tolua_S);
    extendFileUtils(tolua_S);
    extendEventDispatcher(tolua_S);
    extendPipelineDescriptor(tolua_S);

    extendConsole(tolua_S);
    extendTMXLayer(tolua_S);
    extendApplication(tolua_S);
    return 0;
}

static int tolua_cocos_utils_captureNode(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.utils", "cc.utils:captureNode");
    if ((argc == 2 || argc == 3) && lua_isnil(lua_S, 3))
        arg_cur = 2;
    else
    {
        LUA_TRY_INVOKE(2, [](cc::Node* node, std::function<void(cc::IntrusivePtr<cc::Image>)> callback) {
            cc::utils::captureNode(node, std::move(callback));
        });
        LUA_TRY_INVOKE(3, &cc::utils::captureNode);
    }
    LUA_SINVOKE_FOOTER("2,3");
}

static int tolua_cocos_utils_captureScreen(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.utils", "cc.utils:captureScreen");
    if (argc == 2 && lua_isnil(lua_S, 2))
        arg_cur = 1;
    else
    {
        LUA_TRY_INVOKE(2, static_cast<void(*)(std::function<void(bool, std::string_view)>, std::string_view)>(&cc::utils::captureScreen));
    }
    LUA_SINVOKE_FOOTER("2");
}

static int tolua_cocos_utils_findChildren(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.utils", "cc.utils:findChildren");
    LUA_TRY_INVOKE_R(2, [](cc::Node* node, std::string_view name) {
        return cc::utils::findChildren(*node, name);
    });
    LUA_SINVOKE_FOOTER("2");
}

int register_all_cc_module_manual(lua_State* tolua_S)
{
    if (nullptr == tolua_S)
        return 0;

    tolua_open(tolua_S);
    tolua_module(tolua_S, "cc", 0);
    tolua_beginmodule(tolua_S, "cc");
    tolua_module(tolua_S, "utils", 0);
    tolua_beginmodule(tolua_S, "utils");
    tolua_function(tolua_S, "captureNode", tolua_cocos_utils_captureNode);
    tolua_function(tolua_S, "captureScreen", tolua_cocos_utils_captureScreen);
    tolua_function(tolua_S, "findChildren", tolua_cocos_utils_findChildren);
    tolua_endmodule(tolua_S);
    tolua_endmodule(tolua_S);

    return 0;
}

static int tolua_cocos_Mat4_getInversed(lua_State* tolua_S)
{
#if CC_DEBUG >= 1
    tolua_Error tolua_err;
    if (!tolua_istable(tolua_S, 1, 0, &tolua_err))
        goto tolua_lerror;
    else
#endif
    {
        cc::Mat4 mat;
        bool ok = lua::luaval_to_native(tolua_S, 1, &mat);
        if (ok)
        {
            lua::native_to_luaval(tolua_S, mat.getInversed());
            return 1;
        }
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'mat4_getInversed'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_Mat4_transformVector(lua_State* tolua_S)
{
    bool ok  = true;
    int argc = lua_gettop(tolua_S);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 2 || argc == 3) /* Allow 3 arguments for compatibility with old version */
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(tolua_S, 1, 0, &tolua_err) || !tolua_istable(tolua_S, 2, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Mat4 mat;
            cc::Vec4 vector;
            cc::Vec4 dst;
            ok &= lua::luaval_to_native(tolua_S, 1, &mat);
            if (!ok)
                return 0;

            ok &= lua::luaval_to_native(tolua_S, 2, &vector);
            if (!ok)
                return 0;

            mat.transformVector(vector, &dst);
            lua::native_to_luaval(tolua_S, dst);
            return 1;
        }
    }
    else if (argc == 5 || argc == 6) /* Allow 6 arguments for compatibility with old version */
    {
        /*
         float x, float y, float z, float w, Vec3* dst
         */
#if CC_DEBUG >= 1
        if (!tolua_istable(tolua_S, 1, 0, &tolua_err) || !tolua_isnumber(tolua_S, 2, 0, &tolua_err) ||
            !tolua_isnumber(tolua_S, 3, 0, &tolua_err) || !tolua_isnumber(tolua_S, 4, 0, &tolua_err) ||
            !tolua_isnumber(tolua_S, 5, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Mat4 mat;
            float x, y, z, w;
            cc::Vec3 dst;
            ok &= lua::luaval_to_native(tolua_S, 1, &mat);
            if (!ok)
                return 0;

            x = tolua_tonumber(tolua_S, 2, 0);
            y = tolua_tonumber(tolua_S, 3, 0);
            z = tolua_tonumber(tolua_S, 4, 0);
            w = tolua_tonumber(tolua_S, 5, 0);

            mat.transformVector(x, y, z, w, &dst);
            lua::native_to_luaval(tolua_S, dst);
            return 1;
        }
    }

    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'mat4_transformVector'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_Mat4_decompose(lua_State* tolua_S)
{
#if CC_DEBUG >= 1
    tolua_Error tolua_err;

    if (!tolua_istable(tolua_S, 1, 0, &tolua_err) ||
        (!lua_isnil(tolua_S, 2) && !tolua_istable(tolua_S, 2, 0, &tolua_err)) ||
        (!lua_isnil(tolua_S, 3) && !tolua_istable(tolua_S, 3, 0, &tolua_err)) ||
        (!lua_isnil(tolua_S, 4) && !tolua_istable(tolua_S, 4, 0, &tolua_err)))
        goto tolua_lerror;
    else
#endif
    {
        cc::Mat4 mat;
        cc::Vec3 scale;
        cc::Quaternion rotation;
        cc::Vec3 translation;
        bool ok = true;

        ok &= lua::luaval_to_native(tolua_S, 1, &mat);
        if (!ok)
            return 0;

        if (lua_isnil(tolua_S, 2) && !lua_isnil(tolua_S, 3) && !lua_isnil(tolua_S, 4))
        {
            ok &= lua::luaval_to_native(tolua_S, 3, &rotation);
            if (!ok)
                return 0;

            ok &= lua::luaval_to_native(tolua_S, 4, &translation);
            if (!ok)
                return 0;

            mat.decompose(nullptr, &rotation, &translation);

            lua_newtable(tolua_S);

            lua_pushstring(tolua_S, "scale");
            lua_pushnil(tolua_S);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "rotation");
            lua::native_to_luaval(tolua_S, rotation);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "translation");
            lua::native_to_luaval(tolua_S, translation);
            lua_rawset(tolua_S, -3);

            return 1;
        }

        if (lua_isnil(tolua_S, 2) && lua_isnil(tolua_S, 3) && !lua_isnil(tolua_S, 4))
        {
            ok &= lua::luaval_to_native(tolua_S, 4, &translation);
            if (!ok)
                return 0;

            mat.decompose(nullptr, nullptr, &translation);

            lua_newtable(tolua_S);

            lua_pushstring(tolua_S, "scale");
            lua_pushnil(tolua_S);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "rotation");
            lua_pushnil(tolua_S);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "translation");
            lua::native_to_luaval(tolua_S, translation);
            lua_rawset(tolua_S, -3);

            return 1;
        }

        if (!lua_isnil(tolua_S, 2) && lua_isnil(tolua_S, 3) && !lua_isnil(tolua_S, 4))
        {
            ok &= lua::luaval_to_native(tolua_S, 2, &scale);
            if (!ok)
                return 0;

            ok &= lua::luaval_to_native(tolua_S, 4, &translation);
            if (!ok)
                return 0;

            mat.decompose(&scale, nullptr, &translation);

            lua_newtable(tolua_S);

            lua_pushstring(tolua_S, "scale");
            lua::native_to_luaval(tolua_S, scale);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "rotation");
            lua_pushnil(tolua_S);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "translation");
            lua::native_to_luaval(tolua_S, translation);
            lua_rawset(tolua_S, -3);

            return 1;
        }

        if (!lua_isnil(tolua_S, 2) && lua_isnil(tolua_S, 3) && lua_isnil(tolua_S, 4))
        {
            ok &= lua::luaval_to_native(tolua_S, 2, &scale);
            if (!ok)
                return 0;

            mat.decompose(&scale, nullptr, nullptr);

            lua_newtable(tolua_S);

            lua_pushstring(tolua_S, "scale");
            lua::native_to_luaval(tolua_S, scale);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "rotation");
            lua_pushnil(tolua_S);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "translation");
            lua_pushnil(tolua_S);
            lua_rawset(tolua_S, -3);

            return 1;
        }

        if (!lua_isnil(tolua_S, 2) && !lua_isnil(tolua_S, 3) && lua_isnil(tolua_S, 4))
        {
            ok &= lua::luaval_to_native(tolua_S, 2, &scale);
            if (!ok)
                return 0;

            ok &= lua::luaval_to_native(tolua_S, 3, &rotation);
            if (!ok)
                return 0;

            mat.decompose(&scale, &rotation, nullptr);

            lua_newtable(tolua_S);

            lua_pushstring(tolua_S, "scale");
            lua::native_to_luaval(tolua_S, scale);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "rotation");
            lua::native_to_luaval(tolua_S, rotation);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "translation");
            lua_pushnil(tolua_S);
            lua_rawset(tolua_S, -3);

            return 1;
        }

        if (lua_isnil(tolua_S, 2) && !lua_isnil(tolua_S, 3) && lua_isnil(tolua_S, 4))
        {
            ok &= lua::luaval_to_native(tolua_S, 3, &rotation);
            if (!ok)
                return 0;

            mat.decompose(nullptr, &rotation, nullptr);

            lua_newtable(tolua_S);

            lua_pushstring(tolua_S, "scale");
            lua_pushnil(tolua_S);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "rotation");
            lua::native_to_luaval(tolua_S, rotation);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "translation");
            lua_pushnil(tolua_S);
            lua_rawset(tolua_S, -3);
        }

        if (!lua_isnil(tolua_S, 2) && !lua_isnil(tolua_S, 3) && !lua_isnil(tolua_S, 4))
        {
            ok &= lua::luaval_to_native(tolua_S, 2, &scale);
            if (!ok)
                return 0;

            ok &= lua::luaval_to_native(tolua_S, 3, &rotation);
            if (!ok)
                return 0;

            ok &= lua::luaval_to_native(tolua_S, 4, &translation);
            if (!ok)
                return 0;

            mat.decompose(&scale, &rotation, &translation);

            lua_newtable(tolua_S);

            lua_pushstring(tolua_S, "scale");
            lua::native_to_luaval(tolua_S, scale);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "rotation");
            lua::native_to_luaval(tolua_S, rotation);
            lua_rawset(tolua_S, -3);

            lua_pushstring(tolua_S, "translation");
            lua::native_to_luaval(tolua_S, translation);
            lua_rawset(tolua_S, -3);

            return 1;
        }

        return 0;
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'mat4_decompose'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_Vec3_cross(lua_State* tolua_S)
{
    int argc = lua_gettop(tolua_S);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif

    if (2 == argc)
    {
#if CC_DEBUG >= 1
        if (!tolua_istable(tolua_S, 1, 0, &tolua_err) || !tolua_istable(tolua_S, 2, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Vec3 cobj;
            cc::Vec3 v;

            bool ok = true;

            ok &= lua::luaval_to_native(tolua_S, 1, &cobj);
            if (!ok)
                return 0;

            ok &= lua::luaval_to_native(tolua_S, 2, &v);
            if (!ok)
                return 0;

            cobj.cross(v);

            lua::native_to_luaval(tolua_S, cobj);
            return 1;
        }
    }
    else if (3 == argc)
    {
#if CC_DEBUG >= 1
        if (!tolua_istable(tolua_S, 1, 0, &tolua_err) || !tolua_istable(tolua_S, 2, 0, &tolua_err) ||
            !tolua_istable(tolua_S, 3, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Vec3 v1;
            cc::Vec3 v2;
            cc::Vec3 dst;
            bool ok = true;

            ok &= lua::luaval_to_native(tolua_S, 1, &v1);
            if (!ok)
                return 0;

            ok &= lua::luaval_to_native(tolua_S, 2, &v2);
            if (!ok)
                return 0;

            ok &= lua::luaval_to_native(tolua_S, 3, &dst);
            if (!ok)
                return 0;

            cc::Vec3::cross(v1, v2, &dst);

            lua::native_to_luaval(tolua_S, dst);
            return 1;
        }
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'MathUtil_gcrossVec3'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_Mat4_multiply(lua_State* tolua_S)
{
#if CC_DEBUG >= 1
    tolua_Error tolua_err;
    if (!tolua_istable(tolua_S, 1, 0, &tolua_err) || !tolua_istable(tolua_S, 2, 0, &tolua_err))
        goto tolua_lerror;
    else
#endif
    {
        cc::Mat4 mat1;
        bool ok = lua::luaval_to_native(tolua_S, 1, &mat1);
        if (!ok)
            return 0;

        cc::Mat4 mat2;
        ok = lua::luaval_to_native(tolua_S, 2, &mat2);
        if (!ok)
            return 0;

        cc::Mat4 ret = mat1 * mat2;
        lua::native_to_luaval(tolua_S, ret);
        return 1;
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'mat4_multiply'.", &tolua_err);
    return 0;
#endif
}

int tolua_cocos_Mat4_translate(lua_State* tolua_S)
{
    bool ok  = true;
    int argc = lua_gettop(tolua_S);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 2)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(tolua_S, 1, 0, &tolua_err) || !tolua_istable(tolua_S, 2, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Mat4 mat;
            cc::Vec3 vec3;
            ok &= lua::luaval_to_native(tolua_S, 1, &mat);
            if (!ok)
                return 0;

            ok &= lua::luaval_to_native(tolua_S, 2, &vec3);
            if (!ok)
                return 0;

            mat.translate(vec3);
            lua::native_to_luaval(tolua_S, mat);
            return 1;
        }
    }

    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'tolua_cocos_Mat4_translate'.", &tolua_err);
    return 0;
#endif
}

int tolua_cocos_Mat4_createRotationZ(lua_State* tolua_S)
{
    bool ok  = true;
    int argc = lua_gettop(tolua_S);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 2)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(tolua_S, 1, 0, &tolua_err) || !tolua_isnumber(tolua_S, 2, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Mat4 mat;
            float angle;
            ok &= lua::luaval_to_native(tolua_S, 1, &mat);
            if (!ok)
                return 0;
            angle = (float)lua_tonumber(tolua_S, 2);
            cc::Mat4::createRotationZ(angle, &mat);
            lua::native_to_luaval(tolua_S, mat);
            return 1;
        }
    }

    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'tolua_cocos_Mat4_createRotationZ'.", &tolua_err);
    return 0;
#endif
}

int tolua_cocos_Mat4_setIdentity(lua_State* tolua_S)
{
    bool ok  = true;
    int argc = lua_gettop(tolua_S);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 1)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(tolua_S, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Mat4 mat;
            ok &= lua::luaval_to_native(tolua_S, 1, &mat);
            if (!ok)
                return 0;
            mat.setIdentity();
            lua::native_to_luaval(tolua_S, mat);
            return 1;
        }
    }

    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'tolua_cocos_Mat4_setIdentity'.", &tolua_err);
    return 0;
#endif
}

int tolua_cocos_Mat4_createTranslation(lua_State* tolua_S)
{
    bool ok  = true;
    int argc = lua_gettop(tolua_S);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 3)
    {
#if CC_DEBUG >= 1

        if (!tolua_isnumber(tolua_S, 1, 0, &tolua_err) || !tolua_isnumber(tolua_S, 2, 0, &tolua_err) ||
            !tolua_isnumber(tolua_S, 3, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Mat4 dst;
            float xTranslation = (float)lua_tonumber(tolua_S, 1);
            float yTranslation = (float)lua_tonumber(tolua_S, 2);
            float zTranslation = (float)lua_tonumber(tolua_S, 3);

            cc::Mat4::createTranslation(xTranslation, yTranslation, zTranslation, &dst);
            lua::native_to_luaval(tolua_S, dst);
            return 1;
        }
    }
    else if (argc == 1)
    {
#if CC_DEBUG >= 1
        if (!tolua_istable(tolua_S, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Vec3 translation;
            cc::Mat4 dst;

            ok &= lua::luaval_to_native(tolua_S, 1, &translation, "cc.Mat4.createTranslation");
            if (!ok)
                return 0;

            cc::Mat4::createTranslation(translation, &dst);
            lua::native_to_luaval(tolua_S, dst);
            return 1;
        }
    }

    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'tolua_cocos_Mat4_createTranslation'.", &tolua_err);
    return 0;
#endif
}

int tolua_cocos_Mat4_createRotation(lua_State* tolua_S)
{
    bool ok  = true;
    int argc = lua_gettop(tolua_S);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 1)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(tolua_S, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Quaternion quat;
            cc::Mat4 dst;

            ok &= lua::luaval_to_native(tolua_S, 1, &quat, "cc.Mat4.createRotation");
            if (!ok)
                return 0;

            cc::Mat4::createRotation(quat, &dst);
            lua::native_to_luaval(tolua_S, dst);
            return 1;
        }
    }
    else if (argc == 2)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(tolua_S, 1, 0, &tolua_err) || !tolua_isnumber(tolua_S, 2, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Vec3 axis;
            cc::Mat4 dst;

            ok &= lua::luaval_to_native(tolua_S, 1, &axis, "cc.Mat4.createRotation");
            if (!ok)
                return 0;

            float angle = (float)tolua_tonumber(tolua_S, 2, 0);

            cc::Mat4::createRotation(axis, angle, &dst);
            lua::native_to_luaval(tolua_S, dst);
            return 1;
        }
    }

    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(tolua_S, "#ferror in function 'tolua_cocos_Mat4_createRotation'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_Vec2_new(lua_State* L)
{
    lua::native_to_luaval(L, Vec2{static_cast<float>(lua_tonumber(L, 1)), static_cast<float>(lua_tonumber(L, 2))});
    return 1;
}

static int tolua_cocos_Vec3_new(lua_State* L)
{
    lua::native_to_luaval(L, Vec3{static_cast<float>(lua_tonumber(L, 1)), static_cast<float>(lua_tonumber(L, 2)),
                                  static_cast<float>(lua_tonumber(L, 3))});
    return 1;
}

static int tolua_cocos_Vec4_new(lua_State* L)
{
    lua::native_to_luaval(L, Vec4{static_cast<float>(lua_tonumber(L, 1)), static_cast<float>(lua_tonumber(L, 2)),
                                  static_cast<float>(lua_tonumber(L, 3)), static_cast<float>(lua_tonumber(L, 4))});
    return 1;
}

int register_all_cc_math_manual(lua_State* tolua_S)
{
    if (nullptr == tolua_S)
        return 0;

    tolua_module(tolua_S, nullptr, 0);
    tolua_beginmodule(tolua_S, nullptr);
    tolua_function(tolua_S, "mat4_getInversed", tolua_cocos_Mat4_getInversed);
    tolua_function(tolua_S, "mat4_transformVector", tolua_cocos_Mat4_transformVector);
    tolua_function(tolua_S, "mat4_decompose", tolua_cocos_Mat4_decompose);
    tolua_function(tolua_S, "mat4_multiply", tolua_cocos_Mat4_multiply);
    tolua_function(tolua_S, "mat4_translate", tolua_cocos_Mat4_translate);
    tolua_function(tolua_S, "mat4_createRotationZ", tolua_cocos_Mat4_createRotationZ);
    tolua_function(tolua_S, "mat4_setIdentity", tolua_cocos_Mat4_setIdentity);
    tolua_function(tolua_S, "mat4_createTranslation", tolua_cocos_Mat4_createTranslation);
    tolua_function(tolua_S, "mat4_createRotation", tolua_cocos_Mat4_createRotation);
    tolua_function(tolua_S, "vec3_cross", tolua_cocos_Vec3_cross);
    tolua_function(tolua_S, "vec2_new", tolua_cocos_Vec2_new);
    tolua_function(tolua_S, "vec3_new", tolua_cocos_Vec3_new);
    tolua_function(tolua_S, "vec4_new", tolua_cocos_Vec4_new);
    tolua_endmodule(tolua_S);
    return 0;
}

int register_all_cc_shaders_manual(lua_State* tolua_S)
{
    if (nullptr == tolua_S)
        return 0;
#define set_lua_field(field)             \
    do                                   \
    {                                    \
        lua_pushstring(tolua_S, #field); \
        lua_pushstring(tolua_S, field);  \
        lua_rawset(tolua_S, -3);         \
    } while (false)

    tolua_open(tolua_S);
    tolua_module(tolua_S, "cc", 0);
    tolua_beginmodule(tolua_S, "cc");
    set_lua_field(positionColor_vert);
    set_lua_field(positionColor_frag);
    set_lua_field(positionTexture_vert);
    set_lua_field(positionTexture_frag);
    set_lua_field(positionTextureColor_vert);
    set_lua_field(positionTextureColor_frag);
    set_lua_field(positionTextureColorAlphaTest_frag);
    set_lua_field(label_normal_frag);
    set_lua_field(label_distanceNormal_frag);
    set_lua_field(labelOutline_frag);
    set_lua_field(labelDistanceFieldGlow_frag);
    set_lua_field(lineColor3D_frag);
    set_lua_field(lineColor3D_vert);
    set_lua_field(positionColorLengthTexture_vert);
    set_lua_field(positionColorLengthTexture_frag);
    set_lua_field(positionColorTextureAsPointsize_vert);
    set_lua_field(position_vert);
    set_lua_field(layer_radialGradient_frag);
    set_lua_field(grayScale_frag);
    set_lua_field(positionUColor_vert);
    set_lua_field(dualSampler_frag);
    set_lua_field(dualSampler_gray_frag);
    set_lua_field(cameraClear_vert);
    set_lua_field(cameraClear_frag);
    set_lua_field(CC3D_color_frag);
    set_lua_field(CC3D_colorNormal_frag);
    set_lua_field(CC3D_colorNormalTexture_frag);
    set_lua_field(CC3D_colorTexture_frag);
    set_lua_field(CC3D_particleTexture_frag);
    set_lua_field(CC3D_particleColor_frag);
    set_lua_field(CC3D_particle_vert);
    set_lua_field(CC3D_positionNormalTexture_vert);
    set_lua_field(CC3D_skinPositionNormalTexture_vert);
    set_lua_field(CC3D_positionTexture_vert);
    set_lua_field(CC3D_skinPositionTexture_vert);
    set_lua_field(CC3D_skybox_frag);
    set_lua_field(CC3D_skybox_vert);
    set_lua_field(CC3D_terrain_frag);
    set_lua_field(CC3D_terrain_vert);
    tolua_endmodule(tolua_S);
    return 0;
}

static int tolua_cocos_bytearray_vec2(lua_State* L)
{
    bool ok  = true;
    int argc = lua_gettop(L);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 1)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(L, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Vec2 arg;
            ok &= lua::luaval_to_native(L, 1, &arg, "tolua_cocos_bytearray_template");
            if (!ok)
                return 0;

            lua_pop(L, 1);
            lua_newtable(L);
            uint8_t* bytes = (uint8_t*)&arg;
            for (auto idx = 0; idx < sizeof(arg); idx++)
            {
                lua_pushnumber(L, bytes[idx]);
                lua_rawseti(L, 1, idx + 1);
            }
            return 1;
        }
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(L, "#ferror in function 'tolua_cocos_bytearray_template'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_bytearray_vec3(lua_State* L)
{
    bool ok  = true;
    int argc = lua_gettop(L);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 1)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(L, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Vec3 arg;
            ok &= lua::luaval_to_native(L, 1, &arg, "tolua_cocos_bytearray_template");
            if (!ok)
                return 0;

            lua_pop(L, 1);
            lua_newtable(L);
            uint8_t* bytes = (uint8_t*)&arg;
            for (auto idx = 0; idx < sizeof(arg); idx++)
            {
                lua_pushnumber(L, bytes[idx]);
                lua_rawseti(L, 1, idx + 1);
            }
            return 1;
        }
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(L, "#ferror in function 'tolua_cocos_bytearray_template'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_bytearray_vec4(lua_State* L)
{
    bool ok  = true;
    int argc = lua_gettop(L);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 1)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(L, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Vec4 arg;
            ok &= lua::luaval_to_native(L, 1, &arg, "tolua_cocos_bytearray_template");
            if (!ok)
                return 0;

            lua_pop(L, 1);
            lua_newtable(L);
            uint8_t* bytes = (uint8_t*)&arg;
            for (auto idx = 0; idx < sizeof(arg); idx++)
            {
                lua_pushnumber(L, bytes[idx]);
                lua_rawseti(L, 1, idx + 1);
            }
            return 1;
        }
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(L, "#ferror in function 'tolua_cocos_bytearray_template'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_bytearray_mat4(lua_State* L)
{
    bool ok  = true;
    int argc = lua_gettop(L);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 1)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(L, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            cc::Mat4 arg;
            ok &= lua::luaval_to_native(L, 1, &arg, "tolua_cocos_bytearray_template");
            if (!ok)
                return 0;

            lua_pop(L, 1);
            lua_newtable(L);
            uint8_t* bytes = (uint8_t*)&arg;
            for (auto idx = 0; idx < sizeof(arg); idx++)
            {
                lua_pushnumber(L, bytes[idx]);
                lua_rawseti(L, 1, idx + 1);
            }
            return 1;
        }
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(L, "#ferror in function 'tolua_cocos_bytearray_template'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_bytearray_int(lua_State* L)
{
    bool ok  = true;
    int argc = lua_gettop(L);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 1)
    {
#if CC_DEBUG >= 1

        if (!tolua_isnumber(L, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            int arg;
            ok &= lua::luaval_to_native(L, 1, &arg, "tolua_cocos_bytearray_template");
            if (!ok)
                return 0;

            lua_pop(L, 1);
            lua_newtable(L);
            uint8_t* bytes = (uint8_t*)&arg;
            for (auto idx = 0; idx < sizeof(arg); idx++)
            {
                lua_pushnumber(L, bytes[idx]);
                lua_rawseti(L, 1, idx + 1);
            }
            return 1;
        }
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(L, "#ferror in function 'tolua_cocos_bytearray_template'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_bytearray_float(lua_State* L)
{
    bool ok  = true;
    int argc = lua_gettop(L);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 1)
    {
#if CC_DEBUG >= 1

        if (!tolua_isnumber(L, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            float arg;
            ok &= luaval_to_float(L, 1, &arg, "tolua_cocos_bytearray_template");
            if (!ok)
                return 0;

            lua_pop(L, 1);
            lua_newtable(L);
            uint8_t* bytes = (uint8_t*)&arg;
            for (auto idx = 0; idx < sizeof(arg); idx++)
            {
                lua_pushnumber(L, bytes[idx]);
                lua_rawseti(L, 1, idx + 1);
            }
            return 1;
        }
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(L, "#ferror in function 'tolua_cocos_bytearray_template'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_bytearray_intv(lua_State* L)
{
    int argc = lua_gettop(L);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 1)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(L, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            int size = lua_objlen(L, 1);
            std::vector<uint8_t> arg(size * sizeof(int));

            int e;
            int* p = (int*)arg.data();

            for (auto idx = 0; idx < size; idx++)
            {
                lua_rawgeti(L, 1, idx + 1);
                lua::luaval_to_native(L, -1, &e, "tolua_cocos_bytearray_elev");
                p[idx] = e;
                lua_pop(L, 1);
            }
            lua_pop(L, 1);
            lua_newtable(L);
            for (size_t idx = 0; idx < arg.size(); idx++)
            {
                lua_pushnumber(L, arg[idx]);
                lua_rawseti(L, 1, idx + 1);
            }
            return 1;
        }
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(L, "#ferror in function 'tolua_cocos_bytearray_elev'.", &tolua_err);
    return 0;
#endif
}

static int tolua_cocos_bytearray_floatv(lua_State* L)
{
    int argc = lua_gettop(L);

#if CC_DEBUG >= 1
    tolua_Error tolua_err;
#endif
    if (argc == 1)
    {
#if CC_DEBUG >= 1

        if (!tolua_istable(L, 1, 0, &tolua_err))
            goto tolua_lerror;
        else
#endif
        {
            int size = lua_objlen(L, 1);
            std::vector<uint8_t> arg(size * sizeof(float));

            float e;
            float* p = (float*)arg.data();

            for (auto idx = 0; idx < size; idx++)
            {
                lua_rawgeti(L, 1, idx + 1);
                luaval_to_float(L, -1, &e, "tolua_cocos_bytearray_elev");
                p[idx] = e;
                lua_pop(L, 1);
            }
            lua_pop(L, 1);
            lua_newtable(L);
            for (auto idx = 0; idx < arg.size(); idx++)
            {
                lua_pushnumber(L, arg[idx]);
                lua_rawseti(L, 1, idx + 1);
            }
            return 1;
        }
    }
    return 0;
#if CC_DEBUG >= 1
tolua_lerror:
    tolua_error(L, "#ferror in function 'tolua_cocos_bytearray_elev'.", &tolua_err);
    return 0;
#endif
}

int register_all_cc_bytearray_manual(lua_State* tolua_S)
{
    if (nullptr == tolua_S)
        return 0;

    tolua_module(tolua_S, "cc", 0);
    tolua_beginmodule(tolua_S, "cc");
    tolua_module(tolua_S, "bytearray", 0);
    tolua_beginmodule(tolua_S, "bytearray");
    tolua_function(tolua_S, "from_vec2", tolua_cocos_bytearray_vec2);
    tolua_function(tolua_S, "from_vec3", tolua_cocos_bytearray_vec3);
    tolua_function(tolua_S, "from_vec4", tolua_cocos_bytearray_vec4);
    tolua_function(tolua_S, "from_mat4", tolua_cocos_bytearray_mat4);
    tolua_function(tolua_S, "from_int", tolua_cocos_bytearray_int);
    tolua_function(tolua_S, "from_float", tolua_cocos_bytearray_float);
    tolua_function(tolua_S, "from_intv", tolua_cocos_bytearray_intv);
    tolua_function(tolua_S, "from_floatv", tolua_cocos_bytearray_floatv);
    tolua_endmodule(tolua_S);
    tolua_endmodule(tolua_S);
    return 0;
}
