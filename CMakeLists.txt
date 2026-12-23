cmake_minimum_required(VERSION 3.20)
project(Boots VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)

option(BOOTS_FETCH_PSYCHIC "Fetch the reviewed Psychic DSP dependency" ON)

add_library(boots_core INTERFACE)
target_include_directories(boots_core INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
    $<INSTALL_INTERFACE:include>
)

if(BOOTS_FETCH_PSYCHIC)
    include(FetchContent)
    # Immutable commit pin inspected on 2026-12-22. Update only after review.
    set(DSP_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(DSP_BUILD_STATIC ON CACHE BOOL "" FORCE)
    set(DSP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(DSP_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        psychic
        GIT_REPOSITORY https://github.com/Cryptic-Systems/Psychic.git
        GIT_TAG        75f33bd7b187cc540b0378f3ede48b475a0465eb
        GIT_SHALLOW    FALSE
    )
    FetchContent_MakeAvailable(psychic)
    if(TARGET dsp_engine_static)
        target_link_libraries(boots_core INTERFACE dsp_engine_static)
    else()
        message(FATAL_ERROR "Pinned Psychic revision did not provide dsp_engine_static")
    endif()
endif()

if(BUILD_TESTING)
    add_executable(boots_safety_tests tests/safety_profile_tests.cpp)
    target_link_libraries(boots_safety_tests PRIVATE boots_core)
    add_test(NAME boots_safety_tests COMMAND boots_safety_tests)

    add_executable(boots_squad_types_tests tests/squad_types_tests.cpp)
    target_link_libraries(boots_squad_types_tests PRIVATE boots_core)
    add_test(NAME boots_squad_types_tests COMMAND boots_squad_types_tests)

    add_executable(boots_squad_admission_gate_tests tests/squad_admission_gate_tests.cpp)
    target_link_libraries(boots_squad_admission_gate_tests PRIVATE boots_core)
    add_test(NAME boots_squad_admission_gate_tests COMMAND boots_squad_admission_gate_tests)

    add_executable(boots_squad_peer_session_tests tests/squad_peer_session_tests.cpp)
    target_link_libraries(boots_squad_peer_session_tests PRIVATE boots_core)
    add_test(NAME boots_squad_peer_session_tests COMMAND boots_squad_peer_session_tests)

    add_executable(boots_squad_peer_state_archive_tests tests/squad_peer_state_archive_tests.cpp)
    target_link_libraries(boots_squad_peer_state_archive_tests PRIVATE boots_core)
    add_test(NAME boots_squad_peer_state_archive_tests COMMAND boots_squad_peer_state_archive_tests)

    add_executable(boots_squad_peer_revocation_tests tests/squad_peer_revocation_tests.cpp)
    target_link_libraries(boots_squad_peer_revocation_tests PRIVATE boots_core)
    add_test(NAME boots_squad_peer_revocation_tests COMMAND boots_squad_peer_revocation_tests)

    add_executable(boots_squad_status_cache_tests tests/squad_status_cache_tests.cpp)
    target_link_libraries(boots_squad_status_cache_tests PRIVATE boots_core)
    add_test(NAME boots_squad_status_cache_tests COMMAND boots_squad_status_cache_tests)

    add_executable(boots_squad_context_bridge_tests tests/squad_context_bridge_tests.cpp)
    target_link_libraries(boots_squad_context_bridge_tests PRIVATE boots_core)
    add_test(NAME boots_squad_context_bridge_tests COMMAND boots_squad_context_bridge_tests)

    add_executable(boots_squad_advisory_event_cache_tests tests/squad_advisory_event_cache_tests.cpp)
    target_link_libraries(boots_squad_advisory_event_cache_tests PRIVATE boots_core)
    add_test(NAME boots_squad_advisory_event_cache_tests COMMAND boots_squad_advisory_event_cache_tests)

    add_executable(boots_squad_event_timeline_tests tests/squad_event_timeline_tests.cpp)
    target_link_libraries(boots_squad_event_timeline_tests PRIVATE boots_core)
    add_test(NAME boots_squad_event_timeline_tests COMMAND boots_squad_event_timeline_tests)

    add_executable(boots_squad_event_timeline_archive_tests tests/squad_event_timeline_archive_tests.cpp)
    target_link_libraries(boots_squad_event_timeline_archive_tests PRIVATE boots_core)
    add_test(NAME boots_squad_event_timeline_archive_tests COMMAND boots_squad_event_timeline_archive_tests)

    add_executable(boots_sensor_observation_tests tests/sensor_observation_tests.cpp)
    target_link_libraries(boots_sensor_observation_tests PRIVATE boots_core)
    add_test(NAME boots_sensor_observation_tests COMMAND boots_sensor_observation_tests)

    add_executable(boots_gravity_tilt_estimator_tests tests/gravity_tilt_estimator_tests.cpp)
    target_link_libraries(boots_gravity_tilt_estimator_tests PRIVATE boots_core)
    add_test(NAME boots_gravity_tilt_estimator_tests COMMAND boots_gravity_tilt_estimator_tests)

    add_executable(boots_sensor_capability_registry_tests tests/sensor_capability_registry_tests.cpp)
    target_link_libraries(boots_sensor_capability_registry_tests PRIVATE boots_core)
    add_test(NAME boots_sensor_capability_registry_tests COMMAND boots_sensor_capability_registry_tests)

    add_executable(boots_local_event_tests tests/local_event_tests.cpp)
    target_link_libraries(boots_local_event_tests PRIVATE boots_core)
    add_test(NAME boots_local_event_tests COMMAND boots_local_event_tests)

    add_executable(boots_desktop_simulator examples/desktop_simulator.cpp)
    target_link_libraries(boots_desktop_simulator PRIVATE boots_core)
    add_test(NAME boots_desktop_simulator_smoke COMMAND boots_desktop_simulator)
    add_test(NAME boots_desktop_simulator_ack COMMAND boots_desktop_simulator --ack)

    add_executable(boots_guardian_supervisor_tests tests/guardian_supervisor_tests.cpp)
    target_link_libraries(boots_guardian_supervisor_tests PRIVATE boots_core)
    add_test(NAME boots_guardian_supervisor_tests COMMAND boots_guardian_supervisor_tests)

    add_executable(boots_wearer_state_estimator_tests tests/wearer_state_estimator_tests.cpp)
    target_link_libraries(boots_wearer_state_estimator_tests PRIVATE boots_core)
    add_test(NAME boots_wearer_state_estimator_tests COMMAND boots_wearer_state_estimator_tests)

    add_executable(boots_contextual_awareness_tests tests/contextual_awareness_tests.cpp)
    target_link_libraries(boots_contextual_awareness_tests PRIVATE boots_core)
    add_test(NAME boots_contextual_awareness_tests COMMAND boots_contextual_awareness_tests)
endif()
