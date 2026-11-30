cmake_minimum_required(VERSION 3.16)
project(AetherEngine VERSION 0.1.0 LANGUAGES C CXX)

add_compile_definitions(_CRT_SECURE_NO_WARNINGS)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(Python3 COMPONENTS Development REQUIRED)

add_library(aether STATIC
    engine/scene/Scene.cpp
    engine/assets/Mesh.cpp
    engine/assets/Material.cpp
    engine/assets/AssetDatabase.cpp
    engine/render/SoftwareRenderer.cpp
    engine/physics/Physics.cpp
    engine/script/ScriptRuntime.cpp
    engine/blueprint/Blueprint.cpp
    engine/gameplay/SaveSystem.cpp
    engine/gameplay/GameRuntime.cpp
)
target_include_directories(aether PUBLIC ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/engine ${CMAKE_SOURCE_DIR}/third_party)
target_link_libraries(aether PUBLIC Python3::Python)

add_executable(aether_cli apps/aether_cli/main.cpp)
target_link_libraries(aether_cli PRIVATE aether)

add_executable(aether_viewport apps/aether_viewport/main.cpp)
target_link_libraries(aether_viewport PRIVATE aether)

add_executable(aether_player apps/aether_player/main.cpp)
target_link_libraries(aether_player PRIVATE aether)

enable_testing()
add_executable(aether_tests
    tests/test_main.cpp
    tests/test_core.cpp
    tests/test_scene.cpp
    tests/test_assets.cpp
    tests/test_render.cpp
    tests/test_physics.cpp
    tests/test_script.cpp
    tests/test_blueprint.cpp
    tests/test_runtime.cpp
)
target_link_libraries(aether_tests PRIVATE aether)
add_test(NAME aether_tests COMMAND aether_tests)
