cmake_minimum_required(VERSION 3.20)
project(ShiseiBrain VERSION 1.10.0 LANGUAGES CXX)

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

if(SHISEI_ENABLE_HIP)
    message(STATUS "HIP backend sources are present in gpu/. Build them with AMD HIP SDK/hipcc and link against shisei_core.")
endif()

if(SHISEI_BUILD_TESTS)
    enable_testing()

    add_executable(shisei_smoke tests/smoke.cpp)
    target_link_libraries(shisei_smoke PRIVATE shisei_core)
    add_test(NAME shisei_smoke COMMAND shisei_smoke)

    add_executable(shisei_development tests/development.cpp)
    target_link_libraries(shisei_development PRIVATE shisei_core)
    add_test(NAME shisei_development COMMAND shisei_development)

    add_executable(shisei_sensorimotor tests/sensorimotor.cpp)
    target_link_libraries(shisei_sensorimotor PRIVATE shisei_core)
    add_test(NAME shisei_sensorimotor COMMAND shisei_sensorimotor)

    add_executable(shisei_sensorimotor_scale tests/sensorimotor_scale.cpp)
    target_link_libraries(shisei_sensorimotor_scale PRIVATE shisei_core)
    add_test(NAME shisei_sensorimotor_scale COMMAND shisei_sensorimotor_scale)

    add_executable(shisei_motor_repertoire tests/motor_repertoire.cpp)
    target_link_libraries(shisei_motor_repertoire PRIVATE shisei_core)
    add_test(NAME shisei_motor_repertoire COMMAND shisei_motor_repertoire)

    add_executable(shisei_episodic_binding tests/episodic_binding.cpp)
    target_link_libraries(shisei_episodic_binding PRIVATE shisei_core)
    add_test(NAME shisei_episodic_binding COMMAND shisei_episodic_binding)

    add_executable(shisei_temporal_episode tests/temporal_episode.cpp)
    target_link_libraries(shisei_temporal_episode PRIVATE shisei_core)
    add_test(NAME shisei_temporal_episode COMMAND shisei_temporal_episode)

    add_executable(shisei_interference_recall tests/interference_recall.cpp)
    target_link_libraries(shisei_interference_recall PRIVATE shisei_core)
    add_test(NAME shisei_interference_recall COMMAND shisei_interference_recall)

    add_executable(shisei_vision tests/vision.cpp)
    target_link_libraries(shisei_vision PRIVATE shisei_core)
    add_test(NAME shisei_vision COMMAND shisei_vision)

    add_executable(shisei_vision_state tests/vision_state.cpp)
    target_link_libraries(shisei_vision_state PRIVATE shisei_core)
    add_test(NAME shisei_vision_state COMMAND shisei_vision_state)
endif()
