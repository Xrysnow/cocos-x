
project(EffekseerForCocos)

if (APPLE)

add_library(EffekseerForCocos
    STATIC
    EffekseerForCocos.cpp
    EffekseerForCocos.h
    Metal/Effekseer+Metal.mm
    GL/Effekseer+GL.cpp)

else()

add_library(EffekseerForCocos
    STATIC
    EffekseerForCocos.cpp
    EffekseerForCocos.h
    GL/Effekseer+GL.cpp)

endif()

add_library(EffekseerForCocos2d-x ALIAS EffekseerForCocos)

target_include_directories(${PROJECT_NAME} 
    PUBLIC ../Effekseer/
    PUBLIC ../EffekseerRendererCommon/
    PUBLIC ../
    PUBLIC ./
    PRIVATE ../3rdParty/LLGI/src/)

if (APPLE)
    target_include_directories(${PROJECT_NAME} 
        PUBLIC ../EffekseerRendererMetal/)

    target_link_libraries(${PROJECT_NAME} PRIVATE EffekseerRendererMetal)

    add_dependencies(${PROJECT_NAME} EffekseerRendererMetal)

    # add_dependencies(${PROJECT_NAME} EffekseerRendererGL)
else()
    target_include_directories(${PROJECT_NAME} 
        PUBLIC ../EffekseerRendererGL/)

    target_link_libraries(${PROJECT_NAME} PRIVATE EffekseerRendererGL)

    add_dependencies(${PROJECT_NAME} EffekseerRendererGL)
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE Effekseer)

add_dependencies(${PROJECT_NAME} Effekseer)

setup_ax_extension_config(${PROJECT_NAME})
