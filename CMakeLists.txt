cmake_minimum_required(VERSION 3.21)
project(lacuna VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(ENABLE_COVERAGE "Enable source-based code coverage" OFF)

# Warnings and sanitizers apply to our targets only.
add_library(project_options INTERFACE)
if(MSVC)
    target_compile_options(project_options INTERFACE /W4 /WX)
else()
    target_compile_options(project_options INTERFACE -Wall -Wextra -Wpedantic -Werror)
    if(ENABLE_SANITIZERS)
        target_compile_options(
            project_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(project_options INTERFACE -fsanitize=address,undefined)
    endif()
    if(ENABLE_COVERAGE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(
            project_options INTERFACE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(project_options INTERFACE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endif()
if(WIN32)
    target_compile_definitions(
        project_options INTERFACE _CRT_SECURE_NO_WARNINGS _ALLOW_COMPILER_AND_STL_VERSION_MISMATCH)
endif()

add_library(lacuna_core
    src/core/rle.cpp
    src/core/huffman.cpp
    src/core/lz77.cpp
    src/core/deflate.cpp
    src/core/container.cpp
    src/io/file_io.cpp
    src/benchmark/benchmark.cpp
    src/cli/terminal.cpp
    src/cli/cli.cpp
)
target_include_directories(lacuna_core PUBLIC src)
target_link_libraries(lacuna_core PUBLIC project_options)

add_executable(lacuna src/main.cpp)
target_link_libraries(lacuna PRIVATE lacuna_core)

enable_testing()
add_executable(unit_tests tests/unit_tests.cpp)
target_link_libraries(unit_tests PRIVATE lacuna_core)
add_test(NAME unit_tests COMMAND unit_tests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(cli_tests tests/cli_tests.cpp)
target_link_libraries(cli_tests PRIVATE lacuna_core)
add_test(NAME cli_tests COMMAND cli_tests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
add_test(
    NAME integration_test
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration_test.sh $<TARGET_FILE:lacuna>
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

install(TARGETS lacuna RUNTIME DESTINATION bin)
