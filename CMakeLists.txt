cmake_minimum_required(VERSION 3.25)
project(engine_core VERSION 1.3.0 LANGUAGES CXX)

# ── C++20 必須 ──────────────────────────────────────────
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ── プラットフォーム検出 ─────────────────────────────────
if(APPLE)
    set(PLATFORM_MACOS TRUE)
elseif(UNIX)
    set(PLATFORM_LINUX TRUE)
elseif(WIN32)
    set(PLATFORM_WINDOWS TRUE)
endif()

# ── ソースファイル ───────────────────────────────────────
set(ENGINE_SOURCES
    # Core
    src/core/memory.cpp
    src/core/log.cpp
    src/core/reflection.cpp
    src/core/task_graph.cpp
    # ECS
    src/ecs/archetype.cpp
    src/ecs/world.cpp
    src/ecs/system.cpp
    src/ecs/command_buffer.cpp
    # Input
    src/input/input_system.cpp
    # Scene
    src/scene/scene_graph.cpp
    src/scene/transform.cpp
    # Resource
    src/resource/vfs.cpp
    src/resource/resource_manager.cpp
    # Render
    src/render/render_graph.cpp
    src/render/render_backend.cpp
    # Physics
    src/physics/physics_world.cpp
    # Audio
    src/audio/audio_system.cpp
    # Network
    src/network/net_system.cpp
    # Script
    src/script/script_runtime.cpp
    # Build
    src/build/build_pipeline.cpp
    # Plugin Entry
    src/plugin.cpp
)

# ── はじむインクルードパス ────────────────────────────────
set(HAJIMU_INCLUDE_DIR "" CACHE PATH "はじむ include path")
if(NOT HAJIMU_INCLUDE_DIR)
    if(EXISTS "${CMAKE_SOURCE_DIR}/../../jp/include")
        set(HAJIMU_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/../../jp/include")
    elseif(EXISTS "/usr/local/include/hajimu")
        set(HAJIMU_INCLUDE_DIR "/usr/local/include/hajimu")
    else()
        set(HAJIMU_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/include")
    endif()
endif()

# ── 共有ライブラリ (.hjp) ────────────────────────────────
add_library(engine_core SHARED ${ENGINE_SOURCES})

target_include_directories(engine_core PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${HAJIMU_INCLUDE_DIR}
)

target_compile_options(engine_core PRIVATE
    -Wall -Wextra -O2
    $<$<PLATFORM_ID:Darwin>:-fPIC>
    $<$<PLATFORM_ID:Linux>:-fPIC>
)

# ── プラットフォーム固有リンク ────────────────────────────
if(APPLE)
    target_link_libraries(engine_core PRIVATE pthread)
elseif(UNIX)
    target_link_libraries(engine_core PRIVATE pthread)
elseif(WIN32)
    # Win32 — no extra libs needed
endif()

# ── 出力名 = engine_core.hjp ────────────────────────────
set_target_properties(engine_core PROPERTIES
    PREFIX ""
    SUFFIX ".hjp"
    OUTPUT_NAME "engine_core"
)

# ── テスト ───────────────────────────────────────────────
option(BUILD_TESTS "テストをビルドする" OFF)
if(BUILD_TESTS)
    enable_testing()
    add_executable(test_ecs tests/test_ecs.cpp)
    target_include_directories(test_ecs PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${HAJIMU_INCLUDE_DIR}
    )
    target_link_libraries(test_ecs PRIVATE engine_core)
    add_test(NAME test_ecs COMMAND test_ecs)
    add_executable(test_scene tests/test_scene.cpp)
    target_link_libraries(test_scene PRIVATE engine_core)
    add_test(NAME test_scene COMMAND test_scene)
    add_executable(test_affine tests/test_affine.cpp)
    target_include_directories(test_affine PRIVATE ${CMAKE_SOURCE_DIR}/include)
    add_test(NAME test_affine COMMAND test_affine)
    find_package(Threads REQUIRED)
    add_executable(test_resource_lifetime tests/test_resource_lifetime.cpp)
    target_link_libraries(test_resource_lifetime PRIVATE engine_core Threads::Threads)
    add_test(NAME test_resource_lifetime COMMAND test_resource_lifetime ${CMAKE_SOURCE_DIR}/tests)
    set_tests_properties(test_resource_lifetime PROPERTIES TIMEOUT 20)
    add_executable(test_precision_points tests/test_precision_points.cpp)
    target_include_directories(test_precision_points PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_link_libraries(test_precision_points PRIVATE Threads::Threads)
    add_test(NAME test_precision_points COMMAND test_precision_points)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(DEFINED ENV{HAJIMU} AND Python3_Interpreter_FOUND)
        add_test(NAME test_precision_runtime COMMAND ${CMAKE_COMMAND} -E env "ENGINE_PLUGIN=$<TARGET_FILE:engine_core>" ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/precise_display.py)
    endif()
endif()

# ジョブテストは ECS やプラグインのABIとは独立して実行できる。
option(BUILD_JOB_TESTS "ジョブの完了・再実行テストをビルドする" OFF)
if(BUILD_JOB_TESTS OR BUILD_TESTS)
    enable_testing()
    find_package(Threads REQUIRED)
    add_executable(test_task_graph tests/test_task_graph.cpp src/core/task_graph.cpp src/core/log.cpp)
    target_include_directories(test_task_graph PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_link_libraries(test_task_graph PRIVATE Threads::Threads)
    add_test(NAME test_task_graph COMMAND test_task_graph)
    set_tests_properties(test_task_graph PROPERTIES TIMEOUT 15)
endif()

# ── インストール ─────────────────────────────────────────
install(TARGETS engine_core
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)
install(DIRECTORY include/engine DESTINATION include)
