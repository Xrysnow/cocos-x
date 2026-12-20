cmake_minimum_required(VERSION 3.21)
project(CocosBundledPhysX LANGUAGES C CXX)

# Use only the submodule directly below this cocos-x checkout.
get_filename_component(sdk "${CMAKE_CURRENT_LIST_DIR}/../../../external/PhysX-Cross" ABSOLUTE)
set(PHYSX_PACKAGE_WITH_CCT ON)
add_subdirectory("${sdk}/cmake/package" package)
export(EXPORT PhysXTargets NAMESPACE PhysX:: FILE "${CMAKE_BINARY_DIR}/CocosPhysXTargets.cmake")
