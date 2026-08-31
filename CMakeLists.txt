cmake_minimum_required(VERSION 3.20)
project(ShiseiBrain VERSION 2.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SHISEI_BUILD_TESTS "Build regression tests" ON)
option(SHISEI_ENABLE_HIP "Build the optional AMD HIP hot-tier backend" OFF)

add_library(shisei_core
    src/brain_core.cpp
    src/brain_motor.cpp
    src/brain_experience.cpp
    src/memory.cpp
    src/checkpoint.cpp
    src/vision.cpp
    src/visual_detail_cortex.cpp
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
add_executable(shisei_nursery src/nursery.cpp)
target_link_libraries(shisei_nursery PRIVATE shisei_core)
add_executable(shisei_motor_probe src/motor_probe.cpp)
target_link_libraries(shisei_motor_probe PRIVATE shisei_core)
add_executable(shisei_vision_probe src/vision_probe.cpp)
target_link_libraries(shisei_vision_probe PRIVATE shisei_core)
add_executable(shisei_percept_probe src/percept_probe.cpp)
target_link_libraries(shisei_percept_probe PRIVATE shisei_core)
add_executable(shisei_vision_v4_probe src/vision_v4_probe.cpp)
target_link_libraries(shisei_vision_v4_probe PRIVATE shisei_core)
add_executable(shisei_growth_probe src/growth_probe.cpp)
target_link_libraries(shisei_growth_probe PRIVATE shisei_core)
add_executable(shisei_visual_detail_v3_probe src/visual_detail_v3_probe.cpp)
target_link_libraries(shisei_visual_detail_v3_probe PRIVATE shisei_core)

add_executable(shisei_episode_probe src/episode_probe.cpp)
target_link_libraries(shisei_episode_probe PRIVATE shisei_core)

if(SHISEI_ENABLE_HIP)
    message(STATUS "HIP backend sources are present in gpu/. Build them with AMD HIP SDK/hipcc and link against shisei_core.")
endif()

if(SHISEI_BUILD_TESTS)
    enable_testing()
    foreach(test_name smoke development sensorimotor sensorimotor_scale motor_repertoire episodic_binding temporal_episode interference_recall vision vision_state vision_v4 early_visual_cortex developmental_growth visual_detail_v3 active_vision)
        add_executable(shisei_${test_name} tests/${test_name}.cpp)
        target_link_libraries(shisei_${test_name} PRIVATE shisei_core)
        # Regression tests intentionally use assert(). Release builds define
        # NDEBUG globally, so undefine it for test translation units; otherwise
        # a green CI run can silently execute zero assertions.
        if(MSVC)
            target_compile_options(shisei_${test_name} PRIVATE /UNDEBUG)
        else()
            target_compile_options(shisei_${test_name} PRIVATE -UNDEBUG)
        endif()
        add_test(NAME shisei_${test_name} COMMAND shisei_${test_name})
    endforeach()
endif()
