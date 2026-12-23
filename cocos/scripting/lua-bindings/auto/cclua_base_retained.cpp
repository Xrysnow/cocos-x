#include "scripting/lua-bindings/auto/cclua_base_auto.hpp"
#include "lua_conversion/lua_conversion.hpp"
#include "cocos.h"
#include "2d/ProtectedNode.h"
#include "scripting/lua-bindings/manual/tolua_fix.h"
#include "scripting/lua-bindings/manual/LuaBasicConversions.h"

void register_cc_font_manual(lua_State* L);
void register_cc_file_read_manual(lua_State* L);
void register_cc_zip_manual(lua_State* L);

// Platform-specific view factories.

int lua_cc_base_RenderViewImpl_create(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.RenderViewImpl", "cc.RenderViewImpl:create");
    LUA_TRY_INVOKE_R(1, ([](std::string_view name) { return cc::RenderViewImpl::create(name); }));
#if CC_TARGET_PLATFORM == CC_PLATFORM_WIN32 || CC_TARGET_PLATFORM == CC_PLATFORM_MAC || CC_TARGET_PLATFORM == CC_PLATFORM_LINUX
    LUA_TRY_INVOKE_R(2, ([](std::string_view name, bool resizable) { return cc::RenderViewImpl::create(name, resizable); }));
#endif
    LUA_SINVOKE_FOOTER("1,2");
}
int lua_cc_base_RenderViewImpl_createWithRect(lua_State* lua_S)
{
    LUA_SINVOKE_HEADER("cc.RenderViewImpl", "cc.RenderViewImpl:createWithRect");
    LUA_TRY_INVOKE_R(2, ([](std::string_view name, cc::Rect rect) { return cc::RenderViewImpl::createWithRect(name, rect); }));
    LUA_TRY_INVOKE_R(3, ([](std::string_view name, cc::Rect rect, float zoom) { return cc::RenderViewImpl::createWithRect(name, rect, zoom); }));
#if CC_TARGET_PLATFORM != CC_PLATFORM_IOS
    LUA_TRY_INVOKE_R(4, ([](std::string_view name, cc::Rect rect, float zoom, bool resizable) { return cc::RenderViewImpl::createWithRect(name, rect, zoom, resizable); }));
    LUA_SINVOKE_FOOTER("2,3,4");
#else
    LUA_SINVOKE_FOOTER("2,3");
#endif
}

int register_all_cc_base_retained(lua_State* L)
{
	luaL_getmetatable(L, "cc.RenderViewImpl");
	if (lua_istable(L, -1)) {
		tolua_function(L, "create", lua_cc_base_RenderViewImpl_create);
		tolua_function(L, "createWithRect", lua_cc_base_RenderViewImpl_createWithRect);
	}
	lua_pop(L, 1);
	register_cc_font_manual(L);
	register_cc_file_read_manual(L);
	register_cc_zip_manual(L);
	return 0;
}
