find_package(GTest REQUIRED)
include(GoogleTest)

set(LOGIC_SYSTEM_SOURCES
    ${CMAKE_SOURCE_DIR}/src/systems/TimerSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/AnimationSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/IdsMapSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/ScoreSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/CameraSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/PhysicSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/Log.cpp
    ${CMAKE_SOURCE_DIR}/src/GameMap.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/TileSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/EnemySystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/FlagSystem.cpp
)

set(TEST_SOURCES
    test_ecs_core.cpp
    test_components.cpp
    test_spatial_map.cpp
    test_ecs_events.cpp
    test_timer_animation.cpp
    test_score.cpp
    test_camera.cpp
    test_physic.cpp
    test_game_map.cpp
    test_enemy_kill.cpp
    test_tiles.cpp
)

add_executable(mario_maker_tests ${TEST_SOURCES} ${LOGIC_SYSTEM_SOURCES})

target_include_directories(mario_maker_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/include/systems
    ${CMAKE_SOURCE_DIR}/include/renderers
    ${TMXLITE_INCLUDE_DIR}
)

target_link_libraries(mario_maker_tests PRIVATE GTest::gtest_main raylib ${TMXLITE_LIBRARIES})

set_target_properties(mario_maker_tests PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)

gtest_discover_tests(mario_maker_tests)
