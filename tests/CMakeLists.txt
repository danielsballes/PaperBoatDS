# Unit tests, as a standalone CMake project so they build in seconds without
# libultraship, Torch or SDL:
#
#   cmake -S tests -B build/tests -G Ninja
#   cmake --build build/tests -j4
#   ctest --test-dir build/tests --output-on-failure
#
# Only code with no engine dependencies belongs in paperboat_testable. Keep the
# logic worth testing in small, pure modules under src/port and list them here.
# Tests must never read ROM data: build synthetic inputs instead.
cmake_minimum_required(VERSION 3.24)

project(PaperboatTests LANGUAGES CXX)
enable_testing()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif()

option(PAPERBOAT_TESTS_SANITIZE "Build the tests with AddressSanitizer and UBSan" ON)
option(PAPERBOAT_TESTS_CLANG_TIDY "Run clang-tidy over the code under test while compiling it" OFF)

get_filename_component(PAPERBOAT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.18.0
    GIT_SHALLOW TRUE
)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# The game gets nlohmann_json through libultraship; the tests fetch the same header-only library.
FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
)
FetchContent_MakeAvailable(nlohmann_json)

if(PAPERBOAT_TESTS_SANITIZE AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

# The production sources under test, compiled exactly as the game sees them.
add_library(paperboat_testable STATIC
    ${PAPERBOAT_ROOT}/src/port/DevTools/JumpLogic.cpp
    ${PAPERBOAT_ROOT}/src/port/audio/AudioQueueMonitor.cpp
    ${PAPERBOAT_ROOT}/src/port/patches/MapTextureFormat.cpp
    ${PAPERBOAT_ROOT}/src/port/lang/Language.cpp
    ${PAPERBOAT_ROOT}/src/port/lang/FileMenuMessages.cpp
    ${PAPERBOAT_ROOT}/src/port/lang/PauseMenuMessages.cpp
    ${PAPERBOAT_ROOT}/src/port/lang/MessageArchive.cpp
    ${PAPERBOAT_ROOT}/src/port/lang/LanguagePack.cpp
    ${PAPERBOAT_ROOT}/src/port/lang/PalMessageIndex.cpp
    ${PAPERBOAT_ROOT}/src/port/rom/RomFiles.cpp
    ${PAPERBOAT_ROOT}/src/port/rom/RomFormat.cpp
    ${PAPERBOAT_ROOT}/src/port/save/SaveLocation.cpp
)
target_include_directories(paperboat_testable PUBLIC ${PAPERBOAT_ROOT}/src)
target_link_libraries(paperboat_testable PUBLIC nlohmann_json::nlohmann_json)
if(MSVC)
    target_compile_options(paperboat_testable PRIVATE /W4 /WX)
else()
    target_compile_options(paperboat_testable PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

if(PAPERBOAT_TESTS_CLANG_TIDY)
    find_program(CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)
    set_target_properties(paperboat_testable PROPERTIES
        CXX_CLANG_TIDY "${CLANG_TIDY_EXE};--warnings-as-errors=*"
    )
endif()

add_executable(paperboat_tests
    port/DevTools/JumpLogicTest.cpp
    port/audio/AudioQueueMonitorTest.cpp
    port/patches/MapTextureFormatTest.cpp
    port/lang/LanguageTest.cpp
    port/save/SaveLocationTest.cpp
    port/lang/FileMenuMessagesTest.cpp
    port/lang/PauseMenuMessagesTest.cpp
    port/lang/MessageArchiveTest.cpp
    port/lang/LanguagePackTest.cpp
    port/rom/RomFilesTest.cpp
    port/rom/RomFormatTest.cpp
)
target_link_libraries(paperboat_tests PRIVATE paperboat_testable GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(paperboat_tests)
