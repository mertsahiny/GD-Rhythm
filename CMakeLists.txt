cmake_minimum_required(VERSION 3.29)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

project(GD-Rhythm VERSION 0.1.0)

option(GD_RHYTHM_TESTS_ONLY "Build the portable chart core tests without the Geode SDK" OFF)

if (NOT GD_RHYTHM_TESTS_ONLY)
    file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS src/*.cpp)
    add_library(${PROJECT_NAME} SHARED ${SOURCES})

    if (NOT DEFINED ENV{GEODE_SDK})
        message(FATAL_ERROR "Unable to find Geode SDK. Set GEODE_SDK to your Geode SDK directory.")
    endif()

    add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
    setup_geode_mod(${PROJECT_NAME})

    if (WIN32)
        # GeodeFile.cmake links this target with the plain signature,
        # so this target must use the plain signature as well.
        target_link_libraries(${PROJECT_NAME} comdlg32)
    endif()
endif()

include(CTest)
if (BUILD_TESTING)
    add_executable(gd-rhythm-core-tests
        tests/ChartCoreTests.cpp
        src/chart/ChartGenerator.cpp
        src/chart/Judgement.cpp
    )
    target_include_directories(gd-rhythm-core-tests PRIVATE src)
    add_test(NAME gd-rhythm-core-tests COMMAND gd-rhythm-core-tests)
endif()
