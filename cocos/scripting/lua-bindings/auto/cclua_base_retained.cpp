#include "scripting/lua-bindings/auto/cclua_base_auto.hpp"
#include "platform/PlatformConfig.h"
#include "lua.hpp"
#include "RenderViewCompatLua.h"
#include "QueryCompatLua.h"
#include "EventCompatLua.h"

void register_cc_font_manual(lua_State* L);
void register_cc_file_read_manual(lua_State* L);
void register_cc_zip_manual(lua_State* L);

int register_all_cc_base_retained(lua_State* L)
{
	if (luaL_loadbuffer(L, renderViewCompatLua, sizeof(renderViewCompatLua) - 1, "@cc/RenderViewCompat.lua"))
		return lua_error(L);
	lua_pushboolean(L, CC_TARGET_PLATFORM == CC_PLATFORM_IOS);
	if (lua_pcall(L, 1, 0, 0))
		return lua_error(L);
	if (luaL_loadbuffer(L, queryCompatLua, sizeof(queryCompatLua) - 1, "@cc/QueryCompat.lua") ||
		lua_pcall(L, 0, 0, 0))
		return lua_error(L);
	if (luaL_loadbuffer(L, eventCompatLua, sizeof(eventCompatLua) - 1, "@cc/EventCompat.lua") ||
		lua_pcall(L, 0, 0, 0))
		return lua_error(L);
	register_cc_font_manual(L);
	register_cc_file_read_manual(L);
	register_cc_zip_manual(L);
	return 0;
}
