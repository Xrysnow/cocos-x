set(cocos_root ${COCOS_ROOT_PATH})

set(lua_bindings_manual_headers
    manual/ComponentLua.h
    manual/3d/cclua_3d_manual.h
    manual/LuaStack.h
    manual/LuaEngine.h
    manual/lua_module_register.h
    manual/LuaBridge.h
    manual/LuaBasicConversions.h
    manual/gamepad/cclua_gamepad.hpp
    manual/haptics/cclua_haptics.hpp
    manual/gamepad/cclua_gamepad_conversions.hpp
    manual/haptics/cclua_haptics_conversions.hpp
    manual/cclua_system_info_conversions.hpp
    manual/lua_conversion/lua_conversion.hpp
    manual/lua_conversion/lua_conversion_tolua.hpp
    manual/lua_conversion/detail/base.hpp
    manual/lua_conversion/detail/scalar.hpp
    manual/lua_conversion/detail/containers.hpp
    manual/lua_conversion/detail/conversion.hpp
    manual/lua_conversion/detail/callback_state.hpp
    manual/lua_conversion/detail/callback_from_lua.hpp
    manual/lua_conversion/detail/invoke.hpp
    manual/lua_conversion/detail/value_userdata.hpp
    manual/lua_conversion/detail/callback_to_lua.hpp
    manual/lua_conversion/detail/binding_macros.hpp
    manual/lua_conversion/detail/binding_macros_base.hpp
    manual/lua_conversion/detail/cocos/object.hpp
    manual/lua_conversion/detail/cocos/containers.hpp
    manual/lua_conversion/detail/record.hpp
    manual/lua_conversion/detail/cocos/value_types.hpp
    manual/lua_conversion/detail/cocos/render_types.hpp
    manual/lua_conversion/detail/cocos/particle_types.hpp
    manual/lua_conversion/detail/cocos/geometry.hpp
    manual/lua_conversion/detail/cocos/assets_manager.hpp
    manual/lua_conversion/detail/cocos/app_directories.hpp
    manual/platform/ios/LuaObjcBridge.h
    manual/network/cclua_network_manual.h
    manual/network/lua_xml_http_request.h
    manual/network/lua_downloader.h
    manual/Lua-BindingsExport.h
    manual/tolua_fix.h
    manual/base/LuaScriptHandlerMgr.h
    manual/base/cclua_base_manual.hpp
    manual/base/cclua_file_read.hpp
    manual/CcluaLoader.h
    manual/LuaValue.h
    manual/ui/cclua_ui_manual.hpp
    manual/ui/cclua_ui_values.hpp
    )

set(lua_bindings_manual_files
    manual/LuaBridge.cpp
    manual/LuaEngine.cpp
    manual/LuaStack.cpp
    manual/LuaValue.cpp
    manual/CcluaLoader.cpp
    manual/LuaBasicConversions.cpp
    manual/gamepad/cclua_gamepad.cpp
    manual/haptics/cclua_haptics.cpp
    manual/lua_module_register.cpp
    manual/cclua_file_dialog.cpp
    manual/tolua_fix.cpp
    manual/ComponentLua.cpp
    manual/base/LuaScriptHandlerMgr.cpp
    manual/base/cclua_base_manual.cpp
    manual/base/cclua_font_manual.cpp
    manual/base/cclua_file_read.cpp
    manual/base/cclua_zip.cpp
    manual/3d/cclua_3d_manual.cpp
    manual/network/cclua_network_manual.cpp
    manual/network/lua_xml_http_request.cpp
    manual/network/lua_downloader.cpp
    manual/ui/cclua_ui_manual.cpp
    )

set(lua_bindings_auto_headers
    auto/cclua_gamepad_auto.hpp
    auto/cclua_haptics_auto.hpp
    auto/cclua_system_info_auto.hpp
    auto/cclua_3d_auto.hpp
    auto/cclua_geometry_auto.hpp
    auto/cclua_base_auto.hpp
    auto/cclua_ui_auto.hpp
    auto/cclua_extension_auto.hpp
    auto/cclua_backend_auto.hpp
    )

set(lua_bindings_auto_files
    auto/cclua_gamepad_auto.cpp
    auto/cclua_haptics_auto.cpp
    auto/cclua_system_info_auto.cpp
    auto/cclua_3d_auto.cpp
    auto/cclua_geometry_auto.cpp
    auto/cclua_base_auto.cpp
    auto/cclua_base_auto01.cpp
    auto/cclua_base_auto02.cpp
    auto/cclua_base_auto03.cpp
    auto/cclua_base_auto04.cpp
    auto/cclua_base_auto05.cpp
    auto/cclua_base_auto06.cpp
    auto/cclua_base_retained.cpp
    auto/cclua_extension_auto.cpp
    auto/cclua_ui_auto.cpp
    auto/cclua_ui_auto01.cpp
    auto/cclua_ui_auto02.cpp
    auto/cclua_backend_auto.cpp
    manual/backend/cclua_backend_manual.cpp
    )

if(CC_USE_NAVMESH)
    list(APPEND lua_bindings_manual_headers manual/lua_conversion/detail/cocos/navmesh.hpp)
    list(APPEND lua_bindings_auto_headers auto/cclua_navmesh_auto.hpp)
    list(APPEND lua_bindings_auto_files auto/cclua_navmesh_auto.cpp)
endif()

if(CC_USE_PHYSICS_2D)
    list(APPEND lua_bindings_manual_headers
        manual/lua_conversion/detail/cocos/physics2d.hpp
        manual/physics2d/cclua_physics2d_manual.hpp)
    list(APPEND lua_bindings_manual_files manual/physics2d/cclua_physics2d_manual.cpp)
    list(APPEND lua_bindings_auto_headers auto/cclua_physics2d_auto.hpp)
    list(APPEND lua_bindings_auto_files auto/cclua_physics2d_auto.cpp)
endif()

if(CC_ENABLE_PHYSX)
    list(APPEND lua_bindings_manual_headers manual/physics/cclua_physics.h)
    list(APPEND lua_bindings_auto_headers
        auto/cclua_physics_classes.inc
        auto/cclua_physics_methods.inc)
    list(APPEND lua_bindings_manual_files manual/physics/cclua_physics.cpp)
endif()

if(CC_ENABLE_EXT_SPINE)
    list(APPEND lua_bindings_manual_headers
        manual/spine/cclua_spine_manual.hpp
    )
    list(APPEND lua_bindings_manual_files
        manual/spine/cclua_spine_manual.cpp
    )
    list(APPEND lua_bindings_auto_headers
        auto/cclua_spine_auto.hpp
    )
    list(APPEND lua_bindings_auto_files
        auto/cclua_spine_auto.cpp
    )
endif()

if(APPLE)
    # LuaObjcBridge.mm needed by ios and mac
    set(lua_bindings_manual_headers
        ${lua_bindings_manual_headers}
        manual/platform/ios/LuaObjcBridge.h
        )
    set(lua_bindings_manual_files
        ${lua_bindings_manual_files}
        manual/platform/ios/LuaObjcBridge.mm
        )
endif()

# WebView has no macOS/tvOS backend. UI installs this single generated class
# only when its native implementation is also selected.
if(ANDROID OR (IOS AND NOT TVOS) OR (WINDOWS AND CC_ENABLE_MSEDGE_WEBVIEW2))
    list(APPEND lua_bindings_auto_headers auto/cclua_webview_auto.hpp)
    list(APPEND lua_bindings_auto_files auto/cclua_webview_auto.cpp)
endif()

if(CC_ENABLE_VIDEO_PLATFORM)
    list(APPEND lua_bindings_auto_headers auto/cclua_video_platform_auto.hpp)
    list(APPEND lua_bindings_auto_files auto/cclua_video_platform_auto.cpp)
endif()

if(CC_ENABLE_VIDEO_TEXTURE)
    list(APPEND lua_bindings_auto_headers auto/cclua_video_texture_auto.hpp)
    list(APPEND lua_bindings_auto_files auto/cclua_video_texture_auto.cpp)
    list(APPEND lua_bindings_manual_headers manual/cclua_video_texture_types.hpp)
endif()

set(lua_bindings_files
    ${lua_bindings_manual_files}
    ${lua_bindings_auto_files}
    ${_CC_DEPRECATED_SRC}
    )
set(lua_bindings_headers
    ${lua_bindings_manual_headers}
    ${lua_bindings_auto_headers}
    ${_CC_DEPRECATED_HEADER}
    )

set(lua_bindings_files
    ${lua_bindings_files}
    "${cocos_root}/external/yasio/bindings/lyasio.cpp"
    "manual/yasio_cclua.cpp")

list(APPEND lua_bindings_files ${lua_bindings_headers})

set(COCOS_LUA_LIB luacocos CACHE INTERNAL "The lua bindings lib name" )

# Register the Lua shortcuts even in hosts that do not install the engine scripts.
function(embed_binding_lua script consumer header symbol)
    set(path "${CMAKE_CURRENT_SOURCE_DIR}/${script}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" lua_source)
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${header}" CONTENT [=[
#pragma once
static constexpr char @symbol@[] = R"lua(@lua_source@)lua";
]=] @ONLY)
    set_property(SOURCE "${consumer}" APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}")
endfunction()

embed_binding_lua(manual/haptics/Haptics.lua manual/haptics/cclua_haptics.cpp HapticsLua.h hapticsLua)
embed_binding_lua(manual/base/RenderViewCompat.lua auto/cclua_base_retained.cpp RenderViewCompatLua.h renderViewCompatLua)
embed_binding_lua(manual/base/QueryCompat.lua auto/cclua_base_retained.cpp QueryCompatLua.h queryCompatLua)
embed_binding_lua(manual/base/EventCompat.lua auto/cclua_base_retained.cpp EventCompatLua.h eventCompatLua)
embed_binding_lua(manual/ui/WidgetCompat.lua manual/ui/cclua_ui_manual.cpp WidgetCompatLua.h widgetCompatLua)
embed_binding_lua(manual/3d/GeometryCompat.lua manual/3d/cclua_3d_manual.cpp GeometryCompatLua.h geometryCompatLua)

add_library(${COCOS_LUA_LIB} STATIC ${lua_bindings_files})
add_library(luacocos2d ALIAS ${COCOS_LUA_LIB})
target_link_libraries(${COCOS_LUA_LIB} ${COCOS_CORE_LIB})
if(CC_EXTENSION_LIBS)
    # The archive's dependency contract must also work outside a host app.
    target_link_libraries(${COCOS_LUA_LIB} ${CC_EXTENSION_LIBS})
endif()
add_dependencies(${COCOS_LUA_LIB} ${COCOS_CORE_LIB})

if(MSVC)
    target_compile_options(${COCOS_LUA_LIB} PRIVATE /bigobj)
endif()

get_target_property(lua_ext_depend external CC_LUA_DEPEND)
target_link_libraries(${COCOS_LUA_LIB} ${lua_ext_depend})
if(CC_BUILD_SHARED_LIBS)
    # These bindings own native yasio calls; the core's private implementation
    # libraries are intentionally not part of its public link interface.
    target_link_libraries(${COCOS_LUA_LIB} yasio)
endif()

target_include_directories(${COCOS_LUA_LIB}
    PUBLIC ${cocos_root}/cocos
    PUBLIC ${cocos_root}/external
    PUBLIC ${cocos_root}/external/jni.hpp/include
    PUBLIC ${cocos_root}/external/lua
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/manual
    PRIVATE manual/platform/android
    PRIVATE manual/platform/android/jni
    PRIVATE ${cocos_root}/extensions/spine/runtime/include
    INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/manual
)

if(WINDOWS)
    target_compile_definitions(${COCOS_LUA_LIB} PUBLIC _USRLUASTATIC)
endif()

if(WINDOWS AND CC_ENABLE_VIDEO_PLATFORM)
    target_compile_definitions(${COCOS_LUA_LIB}
        PUBLIC CC_ENABLE_MFMEDIA=1
    )
endif()

set_target_properties(${COCOS_LUA_LIB}
                      PROPERTIES
                      ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
                      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
                      FOLDER "Internal"
                      )

if(XCODE OR VS)
    cocos_mark_code_files("${COCOS_LUA_LIB}")
endif()

if(ANDROID)
    # Keep JNI entry points in a separate archive for whole-archive linking.
    add_library(lua_android_spec STATIC
        manual/platform/android/LuaJavaBridge.cpp
        manual/platform/android/jni/LuaBridge.cpp
    )

    get_target_property(lua_header ${COCOS_LUA_LIB} INTERFACE_INCLUDE_DIRECTORIES)
    get_target_property(tolua_header tolua INTERFACE_INCLUDE_DIRECTORIES)
    target_include_directories(lua_android_spec
        PRIVATE ../..
        PRIVATE manual
        PRIVATE manual/platform/android
        PRIVATE ${lua_header}
        PRIVATE ${tolua_header}
        PRIVATE ../../../core
        PRIVATE ../../../thirdparty
        PRIVATE ../../../thirdparty/robin-map/include
        PRIVATE ../../../thirdparty/jni.hpp/include
    )
    target_link_libraries(lua_android_spec ${COCOS_LUA_LIB})
endif()
