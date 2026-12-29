cmake_minimum_required(VERSION 3.20)
project(ovirix VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_library(ovirix_core STATIC app/src/main/cpp/voxel_world.cpp app/src/main/cpp/chunk_mesh.cpp app/src/main/cpp/player.cpp app/src/main/cpp/touch_controls.cpp app/src/main/cpp/world_generator.cpp app/src/main/cpp/world_stream.cpp)
target_include_directories(ovirix_core PUBLIC app/src/main/cpp)
set_target_properties(ovirix_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(ovirix_core PRIVATE -ffp-contract=off -Wall -Wextra -Wpedantic -Werror)
if(NOT ANDROID)
    enable_testing()
    add_executable(core_tests tests/core_tests.cpp)
    target_link_libraries(core_tests PRIVATE ovirix_core)
    target_compile_options(core_tests PRIVATE -UNDEBUG)
    add_test(NAME core_tests COMMAND core_tests)
    return()
endif()
if(NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "Ovirix supports arm64-v8a only")
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_library(ovirix SHARED
    app/src/main/cpp/native_activity.cpp
    app/src/main/cpp/egl_graphics.cpp
    app/src/main/cpp/voxel_renderer.cpp
    app/src/main/cpp/touch_hud.cpp
)
set_target_properties(ovirix PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)
target_compile_options(ovirix PRIVATE -Wall -Wextra -Wpedantic -Werror)
target_link_options(ovirix PRIVATE -Wl,--no-undefined)
target_link_libraries(ovirix PRIVATE ovirix_core android log EGL GLESv3)
