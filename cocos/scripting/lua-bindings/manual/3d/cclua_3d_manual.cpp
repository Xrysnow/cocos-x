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
#include "scripting/lua-bindings/manual/3d/cclua_3d_manual.h"
#include "scripting/lua-bindings/auto/cclua_3d_auto.hpp"
#include "scripting/lua-bindings/auto/cclua_geometry_auto.hpp"
#include "scripting/lua-bindings/manual/lua_conversion/lua_conversion.hpp"
#include "3d/MeshRenderer.h"
#include "3d/Terrain.h"
#include "GeometryCompatLua.h"

// ThreeD bridges only: shared conversion/invocation owns checks, diagnostics and callbacks.
namespace three_d_binding {
struct Intersection { bool hit; cc::Vec3 point; };
}
namespace lua {
template<> struct to_lua<three_d_binding::Intersection> {
    static void F(lua_State* L, const three_d_binding::Intersection& value) {
        native_to_luaval(L, value.hit);
        native_to_luaval(L, value.point);
    }
};
}

int cclua_3d_MeshRenderer_createAsync(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.MeshRenderer", "cc.MeshRenderer:createAsync");
    const auto start = [](std::string_view model, std::string_view texture,
                          std::function<void(cc::IntrusivePtr<cc::MeshRenderer>)> callback) {
        cc::MeshRenderer::createAsync(model, texture,
            [callback = std::move(callback)](cc::IntrusivePtr<cc::MeshRenderer> mesh, void*) { callback(std::move(mesh)); }, nullptr);
    };
    if (argc == 2 || argc == 3) {
        // Required callable in both checks modes; the owned converter handles its lifetime.
        if (lua_type(lua_S, argc + 1) != LUA_TFUNCTION) arg_cur = argc;
        else {
            LUA_TRY_INVOKE(3, start);
            const auto shortStart = [&](std::string_view model, std::function<void(cc::IntrusivePtr<cc::MeshRenderer>)> callback) {
                start(model, "", std::move(callback));
            };
            LUA_TRY_INVOKE(2, shortStart);
        }
    }
    LUA_SINVOKE_FOOTER("2,3");
}

int cclua_3d_Terrain_intersectRay(lua_State* lua_S)
{
    LUA_INVOKE_HEADER("cc.Terrain", "cc.Terrain:intersectRay");
    const auto intersect = [](const cc::Terrain* self, const cc::Ray& ray) {
        three_d_binding::Intersection result{};
        result.hit = self->getIntersectionPoint(ray, result.point);
        return result;
    };
    LUA_TRY_INVOKE_R(1, intersect);
    LUA_INVOKE_FOOTER("1");
}

static int register_all_cc_3d_manual(lua_State* L)
{
    lua_pushstring(L, "cc.MeshRenderer");
    lua_rawget(L, LUA_REGISTRYINDEX);
    tolua_function(L, "createAsync", cclua_3d_MeshRenderer_createAsync);
    lua_pop(L, 1);
    lua_pushstring(L, "cc.Terrain");
    lua_rawget(L, LUA_REGISTRYINDEX);
    tolua_function(L, "intersectRay", cclua_3d_Terrain_intersectRay);
    lua_pop(L, 1);
    return 0;
}

int register_cocos3d_module(lua_State* L)
{
    lua_getglobal(L, "_G");
    if (lua_istable(L, -1))  // stack:...,_G,
    {
        register_all_cc_3d(L);
        register_all_cc_3d_manual(L);
        register_all_cc_geometry(L);
        if (luaL_loadbuffer(L, geometryCompatLua, sizeof(geometryCompatLua) - 1, "@cc/GeometryCompat.lua") ||
            lua_pcall(L, 0, 0, 0))
            return lua_error(L);
    }
    lua_pop(L, 1);

    return 1;
}
