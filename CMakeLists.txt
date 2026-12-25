cmake_minimum_required(VERSION 3.22)
project(mario_maker)

# Default to an optimized build when the caller did not choose one; gameplay
# frame rate on the larger World 1 maps relies on optimized code.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release RelWithDebInfo MinSizeRel)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

SET(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_SOURCE_DIR}/cmake/modules")

# Setting Raylib

# Set this to the minimal version you want to support
find_package(raylib 6.2 QUIET) # Let CMake search for a raylib-config.cmake
find_package(TMXLITE REQUIRED)

# You could change the QUIET above to REQUIRED and remove this if() clause
# This part downloads raylib and builds it if it's not installed on your system
if (NOT raylib_FOUND) # If there's none, fetch and build raylib
    include(FetchContent)

    FetchContent_Declare(
            raylib
            URL https://github.com/raysan5/raylib/archive/refs/tags/6.2.tar.gz
    )

    FetchContent_GetProperties(raylib)
    if (NOT raylib_POPULATED) # Have we downloaded raylib yet?
        set(FETCHCONTENT_QUIET NO)
        FetchContent_Populate(raylib)

        set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE) # don't build the supplied examples

        # build raylib
        add_subdirectory(${raylib_SOURCE_DIR} ${raylib_BINARY_DIR})

    endif()

endif()

file(GLOB src
        "src/*.cpp"
        "src/systems/*.cpp"
        "src/renderers/*.cpp")
add_executable(mario_maker ${src})

include_directories(
        include
        include/systems
        include/renderers
        ${TMXLITE_INCLUDE_DIR})

target_link_libraries(mario_maker raylib ${TMXLITE_LIBRARIES})

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
