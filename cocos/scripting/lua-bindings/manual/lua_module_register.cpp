/****************************************************************************
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
 Copyright (c) 2020 C4games Ltd.
 Copyright (c) 2021 Bytedance Inc.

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
#include "lua.hpp"

#include "base/ccConfig.h"
#include "scripting/lua-bindings/manual/lua_module_register.h"

#ifdef CC_ENABLE_VIDEO_TEXTURE
    #include "scripting/lua-bindings/auto/cclua_video_texture_auto.hpp"
#endif

#include "scripting/lua-bindings/manual/network/cclua_network_manual.h"
#include "scripting/lua-bindings/auto/cclua_extension_auto.hpp"
#include "scripting/lua-bindings/manual/ui/cclua_ui_manual.hpp"
#include "scripting/lua-bindings/manual/spine/cclua_spine_manual.hpp"
#include "scripting/lua-bindings/manual/3d/cclua_3d_manual.h"
#if CC_USE_PHYSICS
    #include "scripting/lua-bindings/manual/physics/cclua_physics.h"
#endif
#include "scripting/lua-bindings/auto/cclua_navmesh_auto.hpp"
#include "lua_cjson.h"
#include "yasio_cclua.hpp"

static void lua_register_extensions(lua_State* L)
{

    static luaL_Reg lua_exts[] = {{"yasio", luaopen_yasio_cclua}, {"cjson", luaopen_cjson}, {NULL, NULL}};

    lua_getglobal(L, "package");
    lua_getfield(L, -1, "preload");
    auto lib = lua_exts;
    for (; lib->func; ++lib)
    {
        lua_pushcfunction(L, lib->func);
        lua_setfield(L, -2, lib->name);
    }
    lua_pop(L, 2);
}

int lua_module_register(lua_State* L)
{
    // Don't change the module register order unless you know what your are doing
    register_network_module(L);
    register_ui_module(L);
    lua_getglobal(L, "_G");
    if (lua_istable(L, -1))
    {
        register_all_cc_extension(L);
    }
    lua_pop(L, 1);
    // TODO arnold
#ifdef CC_USE_SPINE
    register_spine_module(L);
#endif
    register_cocos3d_module(L);
#if CC_USE_PHYSICS
    register_cc_physics(L);
#endif
#if CC_USE_NAVMESH
    lua_getglobal(L, "_G");
    if (lua_istable(L, -1)) register_all_cc_navmesh(L);
    lua_pop(L, 1);
#endif
#ifdef CC_ENABLE_VIDEO_TEXTURE
    lua_pushvalue(L, LUA_GLOBALSINDEX);
    register_all_cc_video_texture(L);
    lua_pop(L, 1);
#endif

    // register extensions: yaiso, lua-cjson
    lua_register_extensions(L);
    return 1;
}
