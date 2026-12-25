find_package(GTest REQUIRED)
include(GoogleTest)

set(LOGIC_SYSTEM_SOURCES
    ${CMAKE_SOURCE_DIR}/src/systems/TimerSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/AnimationSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/IdsMapSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/ScoreSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/CameraSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/PhysicSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/FlagSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/PortalSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/LiftSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/PlayerLifecycleSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/TileSystem.cpp
    ${CMAKE_SOURCE_DIR}/src/systems/PlayerSystem.cpp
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
    test_gamemap.cpp
    test_flag.cpp
    test_portal.cpp
    test_lift.cpp
    test_player_lifecycle.cpp
    test_level_transition.cpp
    test_world1_maps.cpp
    test_fireball.cpp
    test_lives.cpp
    test_frame_profiler.cpp
)

add_executable(mario_maker_tests
    ${TEST_SOURCES}
    ${LOGIC_SYSTEM_SOURCES}
    ${CMAKE_SOURCE_DIR}/src/GameMap.cpp
    ${CMAKE_SOURCE_DIR}/src/Log.cpp
    ${CMAKE_SOURCE_DIR}/src/LevelTransition.cpp
    ${CMAKE_SOURCE_DIR}/src/GameRules.cpp
)

target_include_directories(mario_maker_tests PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/include/systems
    ${CMAKE_SOURCE_DIR}/include/renderers
    ${TMXLITE_INCLUDE_DIR}
)

target_link_libraries(mario_maker_tests PRIVATE GTest::gtest_main raylib ${TMXLITE_LIBRARIES})

target_compile_definitions(mario_maker_tests PRIVATE MARIO_MAKER_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets")

set_target_properties(mario_maker_tests PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)

gtest_discover_tests(mario_maker_tests)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME world1_tmx_converter_check
             COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/convert_world1_maps.py --check)
    add_test(NAME world1_sprites_check
             COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/build_world1_sprites.py --check)
    add_test(NAME world1_pipe_sound_check
             COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/generate_pipe_sound.py --check)
endif()
