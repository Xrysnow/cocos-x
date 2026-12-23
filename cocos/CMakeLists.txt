#/****************************************************************************
# Copyright (c) 2013 cocos2d-x.org
# Copyright (c) 2014 martell malone
# Copyright (c) 2015-2017 Chukong Technologies Inc.
#
# http://www.cocos2d-x.org
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:

# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.

# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
# ****************************************************************************/

# this CMakeLists is to generate cocos-x Engine Library
# build libcocos
# build luacocos if BUILD_LUA_LIBS=ON

# The version number
set(COCOS_X_VERSION 4.0)

project(cocos_libs)

if (NOT DEFINED CC_ENABLE_MSEDGE_WEBVIEW2)
    set(CC_ENABLE_MSEDGE_WEBVIEW2 OFF CACHE INTERNAL "Enabling windows webview2" )
endif()

if (NOT DEFINED CC_ENABLE_MFMEDIA)
    set(CC_ENABLE_MFMEDIA OFF CACHE INTERNAL "Enabling microsoft media foundation for windows video player" )
endif()

option(CC_ENABLE_VIDEO_TEXTURE "Build FFmpeg video textures" OFF)
option(CC_ENABLE_FILE_DIALOG "Build native asynchronous file dialogs" ON)

# The legacy Windows selector supplies the default only. An explicitly set
# platform option controls source selection and bindings on every platform.
set(_cc_video_platform_default OFF)
if(ANDROID OR (IOS AND NOT TVOS))
    set(_cc_video_platform_default ON)
elseif(WINDOWS AND CC_ENABLE_MFMEDIA)
    set(_cc_video_platform_default ON)
endif()
option(CC_ENABLE_VIDEO_PLATFORM "Build the platform-native video player" ${_cc_video_platform_default})
unset(_cc_video_platform_default)
if(CC_ENABLE_VIDEO_PLATFORM AND NOT (WINDOWS OR ANDROID OR (IOS AND NOT TVOS)))
    message(FATAL_ERROR "CC_ENABLE_VIDEO_PLATFORM requires Windows, Android or iOS (excluding tvOS)")
endif()

# extensions to build
option(CC_ENABLE_EXT_GUI "Build extension GUI" ON)
option(CC_ENABLE_EXT_ASSETMANAGER "Build extension asset-manager" ON)
option(CC_ENABLE_EXT_PARTICLE3D "Build extension Particle3D" ON)
option(CC_ENABLE_EXT_SPINE "Build extension spine" ON)
option(CC_ENABLE_EXT_DRAGONBONES "Build extension DragonBones" ON)
option(CC_ENABLE_EXT_FAIRYGUI "Build extension FairyGUI" ON)
option(CC_ENABLE_EXT_EFFEKSEER "Build extension Effekseer" OFF)

set(CC_ENABLE_EXT_LUA ${BUILD_LUA_LIBS})

if (CC_ENABLE_EXT_EFFEKSEER AND ANDROID) # effekseer-axmol require use glad
   set(CC_USE_GLAD TRUE CACHE INTERNAL "Forcing use glad for platforms which use GL backend" )
   add_definitions(-DCC_USE_GLAD=1)
endif()

if(XCODE)
    # set(CMAKE_BUILD_WITH_INSTALL_RPATH YES)
    # set(CMAKE_INSTALL_RPATH "@executable_path/Frameworks")
    set(CMAKE_XCODE_ATTRIBUTE_LD_RUNPATH_SEARCH_PATHS "@executable_path/Frameworks" CACHE INTERNAL "")
endif()

if (WIN32)
    option(WIN32_PATH_USE_ACP "" OFF)
    if(NOT WIN32_PATH_USE_ACP)
        add_definitions(-DNTCVT_CP_DEFAULT=CP_UTF8)
    else()
        add_definitions(-DNTCVT_CP_DEFAULT=CP_ACP)
    endif()
endif()

include(2d/CMakeLists.txt)
include(3d/CMakeLists.txt)
include(platform/CMakeLists.txt)
if(CC_USE_PHYSICS_2D)
    include(physics2d/CMakeLists.txt)
endif()
if(CC_ENABLE_PHYSX)
    include(physics/CMakeLists.txt)
endif()
include(math/CMakeLists.txt)
if(CC_USE_NAVMESH)
    include(navmesh/CMakeLists.txt)
endif()
include(renderer/CMakeLists.txt)
include(base/CMakeLists.txt)
include(io/CMakeLists.txt)
include(ui/CMakeLists.txt)
include(network/CMakeLists.txt)
include(audio/CMakeLists.txt)
include(input/gamepad/CMakeLists.txt)
include(haptics/CMakeLists.txt)

set(COCOS_HEADER cocos.h
    cocos2d.h
    ${COCOS_2D_HEADER}
    ${COCOS_3D_HEADER}
    ${COCOS_PLATFORM_HEADER}
    ${COCOS_PHYSICS2D_HEADER}
    ${COCOS_PHYSICS_HEADER}
    ${COCOS_MATH_HEADER}
    ${COCOS_NAVMESH_HEADER}
    ${COCOS_RENDERER_HEADER}
    ${COCOS_BASE_HEADER}
    ${COCOS_IO_HEADER}
    ${COCOS_AUDIO_HEADER}
    ${COCOS_UI_HEADER}
    ${COCOS_NETWORK_HEADER}
    ${COCOS_GAMEPAD_HEADER}
    ${COCOS_HAPTICS_HEADER}
    )

set(COCOS_SRC cocos.cpp
    ${COCOS_2D_SRC}
    ${COCOS_3D_SRC}
    ${COCOS_PLATFORM_SRC}
    ${COCOS_PHYSICS2D_SRC}
    ${COCOS_PHYSICS_SRC}
    ${COCOS_MATH_SRC}
    ${COCOS_NAVMESH_SRC}
    ${COCOS_RENDERER_SRC}
    ${COCOS_BASE_SRC}
    ${COCOS_IO_SRC}
    ${COCOS_AUDIO_SRC}
    ${COCOS_UI_SRC}
    ${COCOS_NETWORK_SRC}
    ${COCOS_GAMEPAD_SRC}
    ${COCOS_HAPTICS_SRC}
    )

list(APPEND COCOS_SRC ${COCOS_HEADER})

if(CC_BUILD_SHARED_LIBS)
    add_library(${COCOS_CORE_LIB} SHARED ${COCOS_SRC})
    # Only the core produces DLL exports. Static consumers such as x_math import them.
    target_compile_definitions(${COCOS_CORE_LIB} PRIVATE _USRDLL _USEGUIDLL)
    set(_cc_core_link_scope PRIVATE)
else()
    add_library(${COCOS_CORE_LIB} STATIC ${COCOS_SRC})
    set(_cc_core_link_scope PUBLIC)
endif()
add_library(cocos2d ALIAS ${COCOS_CORE_LIB})
target_compile_features(${COCOS_CORE_LIB} PUBLIC cxx_std_20)
target_compile_definitions(${COCOS_CORE_LIB} PRIVATE CC_ENABLE_FILE_DIALOG=$<BOOL:${CC_ENABLE_FILE_DIALOG}>)
if(CC_ENABLE_FILE_DIALOG)
    if(WINDOWS)
        target_link_libraries(${COCOS_CORE_LIB} PRIVATE uuid)
    elseif(APPLE)
        target_link_libraries(${COCOS_CORE_LIB} PRIVATE "-framework UniformTypeIdentifiers")
        if(MACOSX)
            target_link_libraries(${COCOS_CORE_LIB} PRIVATE "-framework Security")
        endif()
    endif()
endif()
target_compile_definitions(${COCOS_CORE_LIB} PUBLIC
    CC_ENABLE_VIDEO_PLATFORM=$<BOOL:${CC_ENABLE_VIDEO_PLATFORM}>
    CC_USE_PHYSICS=$<BOOL:${CC_ENABLE_PHYSX}>
    CC_USE_NAVMESH=$<BOOL:${CC_USE_NAVMESH}>
    CC_USE_PHYSICS_2D=$<BOOL:${CC_USE_PHYSICS_2D}>)

# Hosts should provide a stable product ID before adding cocos-x. Do not derive
# application storage identity from the executable name, CWD or release version.
if(NOT DEFINED CC_APP_DIRECTORY_DEFAULT_ID)
    set(CC_APP_DIRECTORY_DEFAULT_ID "org.cocos2d.application")
endif()
if(NOT CC_APP_DIRECTORY_DEFAULT_ID MATCHES "^[a-z0-9_-]+(\\.[a-z0-9_-]+)*$")
    message(FATAL_ERROR "CC_APP_DIRECTORY_DEFAULT_ID must be a stable lowercase dotted application ID")
endif()
target_compile_definitions(${COCOS_CORE_LIB} PRIVATE
    "CC_APP_DIRECTORY_DEFAULT_ID=\"${CC_APP_DIRECTORY_DEFAULT_ID}\"")
if(WINDOWS)
    target_link_libraries(${COCOS_CORE_LIB} PRIVATE shell32 ole32 imm32 comctl32)
endif()
if(COCOS_GAMEPAD_PLATFORM_LIBS)
    target_link_libraries(${COCOS_CORE_LIB} PRIVATE ${COCOS_GAMEPAD_PLATFORM_LIBS})
endif()
if(COCOS_GAMEPAD_PLATFORM_DEFINITIONS)
    target_compile_definitions(${COCOS_CORE_LIB} PRIVATE ${COCOS_GAMEPAD_PLATFORM_DEFINITIONS})
endif()
if(COCOS_AUDIO_PLATFORM_LIBS)
    target_link_libraries(${COCOS_CORE_LIB} PRIVATE ${COCOS_AUDIO_PLATFORM_LIBS})
endif()
if(COCOS_GAMEPAD_APPLE)
    set_source_files_properties(input/gamepad/private/apple/AppleGamepadBackend.mm
        PROPERTIES COMPILE_OPTIONS "-fobjc-arc;-std=c++20")
endif()

if(AUDIO_USE_LIBVORBIS)
    target_compile_definitions(${COCOS_CORE_LIB} PRIVATE AUDIO_USE_LIBVORBIS)
endif()

if(CC_ENABLE_PHYSX)
    include(CocosPhysX)
    cocos_link_physx(${COCOS_CORE_LIB})
endif()

# use external libs
set(BUILD_EXT_RECAST ${CC_USE_NAVMESH})
set(BUILD_EXT_CHIPMUNK ${CC_USE_PHYSICS_2D})
add_subdirectory(${COCOS_ROOT_PATH}/external ${ENGINE_BINARY_PATH}/external)
if(LINUX)
    include(platform/linux/TextInput-deps.cmake)
endif()
if(CC_ENABLE_FILE_DIALOG AND LINUX)
    include(platform/linux/FileDialog-deps.cmake)
endif()
target_link_libraries(${COCOS_CORE_LIB} ${_cc_core_link_scope} external OpenAL ogg)
target_link_libraries(${COCOS_CORE_LIB} PRIVATE libzip::zip)
if(CC_BUILD_SHARED_LIBS)
    # Preserve external's public header requirements across the core DLL boundary.
    # Its implementation libraries remain private to cocos.dll.
    target_include_directories(${COCOS_CORE_LIB} PUBLIC
        $<TARGET_PROPERTY:external,INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(${COCOS_CORE_LIB} PUBLIC
        $<TARGET_PROPERTY:external,INTERFACE_COMPILE_DEFINITIONS>)
endif()

if(CC_ENABLE_VIDEO_TEXTURE)
    include(video/CMakeLists.txt)
    add_subdirectory("${COCOS_ROOT_PATH}/external/ffmpeg-prebuilt"
        "${ENGINE_BINARY_PATH}/external/ffmpeg-prebuilt")
    target_compile_definitions(${COCOS_CORE_LIB} PUBLIC CC_ENABLE_VIDEO_TEXTURE=1)
    target_link_libraries(${COCOS_CORE_LIB} ${_cc_core_link_scope} ext_ffmpeg)
    if(CC_BUILD_SHARED_LIBS)
        target_include_directories(${COCOS_CORE_LIB} PUBLIC
            $<TARGET_PROPERTY:ext_ffmpeg,INTERFACE_INCLUDE_DIRECTORIES>)
    endif()
endif()

# add base macro define and compile options
use_cocos_compile_define(${COCOS_CORE_LIB})
use_cocos_compile_options(${COCOS_CORE_LIB})

# use all platform related system libs
use_cocos_libs_depend(${COCOS_CORE_LIB})

target_include_directories(${COCOS_CORE_LIB}
    PUBLIC ${COCOS_ROOT_PATH}
    PUBLIC ${COCOS_ROOT_PATH}/external
    PUBLIC ${COCOS_ROOT_PATH}/extensions
    PUBLIC ${COCOS_ROOT_PATH}/cocos
    PUBLIC ${COCOS_ROOT_PATH}/cocos/platform

    INTERFACE ${COCOS_ROOT_PATH}/external
    INTERFACE ${COCOS_ROOT_PATH}/extensions
    INTERFACE ${COCOS_ROOT_PATH}/cocos/base
    INTERFACE ${COCOS_ROOT_PATH}/cocos/audio
    INTERFACE ${COCOS_ROOT_PATH}/cocos/platform/${PLATFORM_FOLDER}
)

cocos_configure_base(${COCOS_CORE_LIB})

# Append gfx's original include roots after the core's existing roots.
# gfx sources share the core library/export contract and skip its PCH.
include(gfx/CMakeLists.txt)

set_target_properties(${COCOS_CORE_LIB}
                      PROPERTIES
                      ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
                      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
                      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
                      VERSION "${COCOS_X_VERSION}"
                      FOLDER "Internal"
                      )

if(XCODE OR VS)
    cocos_mark_code_files(${COCOS_CORE_LIB})
endif()

target_precompile_headers(${COCOS_CORE_LIB} PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:cocos.h>")

if(WINDOWS)
    if(CC_ENABLE_MSEDGE_WEBVIEW2)
        find_program(NUGET_EXE NAMES nuget 
            PATHS ${_CC_ROOT_PATH}/tools/external/nuget)
            
        if(NOT NUGET_EXE)
            message(FATAL_ERROR
                "WebView2 requires NuGet. Add nuget.exe to PATH or configure with -DNUGET_EXE=<full path>.")
        endif()
     
        execute_process(
            COMMAND "${NUGET_EXE}" install "Microsoft.Web.WebView2"
                -Version 1.0.992.28 -ExcludeVersion -OutputDirectory "${CMAKE_BINARY_DIR}/packages"
            RESULT_VARIABLE WEBVIEW2_NUGET_RESULT
        )
        if(NOT WEBVIEW2_NUGET_RESULT STREQUAL "0")
            message(FATAL_ERROR "NuGet failed to install Microsoft.Web.WebView2: ${WEBVIEW2_NUGET_RESULT}")
        endif()

        if(CMAKE_GENERATOR STREQUAL "Ninja")
            target_link_libraries(${COCOS_CORE_LIB} PRIVATE ${CMAKE_BINARY_DIR}/packages/Microsoft.Web.WebView2/build/native/${ARCH_ALIAS}/WebView2Loader.dll.lib)
            target_include_directories(${COCOS_CORE_LIB} PUBLIC ${CMAKE_BINARY_DIR}/packages/Microsoft.Web.WebView2/build/native/include)
        else()
            target_link_libraries(${COCOS_CORE_LIB} PRIVATE ${CMAKE_BINARY_DIR}/packages/Microsoft.Web.WebView2/build/native/Microsoft.Web.WebView2.targets)
        endif()
        target_compile_definitions(${COCOS_CORE_LIB} PUBLIC
            CC_ENABLE_MSEDGE_WEBVIEW2=1 CC_HAVE_WEBVIEW2 AX_HAVE_WEBVIEW2)
    endif()
endif()

# engine extensions
add_subdirectory(${COCOS_ROOT_PATH}/extensions ${ENGINE_BINARY_PATH}/extensions)

# Lua bindings include optional extension modules configured above.
if(CC_ENABLE_EXT_LUA)
    add_subdirectory(scripting/lua-bindings)
endif()
