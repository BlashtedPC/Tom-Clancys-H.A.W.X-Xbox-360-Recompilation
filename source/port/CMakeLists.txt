# hawx - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(hawx LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.16.0 REQUIRED CONFIG)
endif ()
rexglue_project(hawx OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(HAWX_HOST_SOURCES src/hawx_hooks.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(hawx_common OBJECT ${HAWX_HOST_SOURCES})
rexglue_setup_host_library(hawx_common)

if (WIN32)
  add_executable(hawx WIN32 src/main.cpp)
else ()
  add_executable(hawx src/main.cpp)
endif ()

rexglue_setup_target(hawx)
target_link_libraries(hawx PRIVATE hawx_common)

include(guide/CMakeLists.txt)
rexglue_guide_attach(hawx)
target_sources(hawx PRIVATE src/hawx_guide_adapter.cpp src/hawx_hud.cpp src/hawx_controls.cpp)
target_include_directories(hawx PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/private-include")
target_link_libraries(hawx PRIVATE SDL3::SDL3)

# The patched renderer (stock 0.16.0 plus HDR output, see sdk-hdr) replaces the SDK's copy.
if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/runtime/rexgpu-xenos-d3d12.dll")
    add_custom_command(TARGET hawx POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/runtime/rexgpu-xenos-d3d12.dll" "$<TARGET_FILE_DIR:hawx>")
endif()
