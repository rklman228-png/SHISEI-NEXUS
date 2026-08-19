cmake_minimum_required(VERSION 3.20)
project(ShiseiBrain VERSION 0.5.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SHISEI_BUILD_TESTS "Build regression tests" ON)
option(SHISEI_ENABLE_HIP "Build the optional AMD HIP hot-tier backend" OFF)

add_library(shisei_core
    src/brain_core.cpp
    src/brain_motor.cpp
    src/brain_composition.cpp
    src/brain_experience.cpp
    src/memory.cpp
    src/checkpoint.cpp
)
target_include_directories(shisei_core PUBLIC include)
target_compile_features(shisei_core PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(shisei_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(shisei_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(shisei src/main.cpp)
target_link_libraries(shisei PRIVATE shisei_core)

if(SHISEI_ENABLE_HIP)
    message(STATUS "HIP backend sources are present in gpu/. Build them with AMD HIP SDK/hipcc and link against shisei_core.")
endif()

if(SHISEI_BUILD_TESTS)
    enable_testing()

    add_executable(shisei_smoke tests/smoke.cpp)
    target_link_libraries(shisei_smoke PRIVATE shisei_core)
    add_test(NAME shisei_smoke COMMAND shisei_smoke)

    add_executable(shisei_sequence tests/sequence.cpp)
    target_link_libraries(shisei_sequence PRIVATE shisei_core)
    add_test(NAME shisei_sequence COMMAND shisei_sequence)

    add_executable(shisei_composition tests/composition.cpp)
    target_link_libraries(shisei_composition PRIVATE shisei_core)
    add_test(NAME shisei_composition COMMAND shisei_composition)
endif()
