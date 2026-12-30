cmake_minimum_required(VERSION 3.15)

set(MOTOR_STANDALONE OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(MOTOR_STANDALONE ON)
    project(motor VERSION 0.1 LANGUAGES CXX)
    include(CTest)
endif()

option(MOTOR_BUILD_TESTS "Build motor's standalone tests" ${MOTOR_STANDALONE})
option(MOTOR_BUILD_EXAMPLE "Build the motor minimal Game example" ${MOTOR_STANDALONE})

add_library(motor STATIC
    src/Camera2D.cpp
    src/Collisions.cpp
    src/Physics.cpp
    src/Quadtree.cpp
    src/RandomArray.cpp
    src/SpriteDefinition.cpp
    src/Vec2.cpp
)
target_include_directories(motor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(motor PUBLIC cxx_std_20)

option(MOTOR_BUILD_AUDIO "Build SDL audio playback and resource support" ON)
if(MOTOR_BUILD_AUDIO)
    find_package(SDL3 CONFIG REQUIRED)
    find_package(SDL3_mixer CONFIG REQUIRED)
    target_sources(motor PRIVATE src/Audio.cpp)
    target_link_libraries(motor PRIVATE SDL3::SDL3 SDL3_mixer::SDL3_mixer)
endif()

option(MOTOR_BUILD_WINDOW "Build SDL window, input, and rendering support" ON)
if(MOTOR_BUILD_WINDOW)
    find_package(SDL3 3.4.0 CONFIG REQUIRED)
    find_package(SDL3_image CONFIG REQUIRED)
    find_package(SDL3_ttf CONFIG REQUIRED)

    set_source_files_properties(third_party/glad/src/glad.c PROPERTIES
        LANGUAGE CXX)

    target_sources(motor PRIVATE
        third_party/glad/src/glad.c
        src/Image.cpp
        src/Window.cpp
        src/SDLRenderBackend.cpp
        src/OpenGLGlyphAtlas.cpp
        src/OpenGLRenderBackend.cpp
        src/render3d/OpenGLRenderer3D.cpp
        src/OpenGLSpriteBatch.cpp
    )
    target_link_libraries(motor PRIVATE
        SDL3::SDL3
        SDL3_image::SDL3_image
        SDL3_ttf::SDL3_ttf
    )
    target_include_directories(motor PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/glad/include)
endif()

set(MOTOR_DEFAULT_BUILD_EXAMPLE_3D OFF)
if(MOTOR_STANDALONE AND MOTOR_BUILD_WINDOW AND MOTOR_BUILD_AUDIO)
    set(MOTOR_DEFAULT_BUILD_EXAMPLE_3D ON)
endif()
option(MOTOR_BUILD_EXAMPLE_3D "Build the motor minimal 3D Game example" ${MOTOR_DEFAULT_BUILD_EXAMPLE_3D})

if(MOTOR_BUILD_WINDOW AND MOTOR_BUILD_AUDIO)
    target_sources(motor PRIVATE src/Engine.cpp)
endif()

if(MOTOR_BUILD_TESTS)
    add_executable(motor_core_tests tests/test_core.cpp)
    target_link_libraries(motor_core_tests PRIVATE motor)
    add_test(NAME motor_core_tests COMMAND motor_core_tests)

    if(MOTOR_BUILD_WINDOW)
        add_executable(motor_window_input_tests tests/test_window_input.cpp)
        target_link_libraries(motor_window_input_tests PRIVATE motor SDL3::SDL3)
        add_test(NAME motor_window_input_tests COMMAND motor_window_input_tests)
    endif()

    if(MOTOR_BUILD_WINDOW AND MOTOR_BUILD_AUDIO)
        add_executable(motor_engine_timing_tests tests/test_engine_timing.cpp)
        target_link_libraries(motor_engine_timing_tests PRIVATE motor)
        add_test(NAME motor_engine_timing_tests COMMAND motor_engine_timing_tests)
    endif()

    if(MOTOR_BUILD_WINDOW AND MOTOR_BUILD_AUDIO)
        add_executable(motor_renderer3d_tests tests/test_renderer3d.cpp)
        target_link_libraries(motor_renderer3d_tests PRIVATE motor SDL3::SDL3)
        target_include_directories(motor_renderer3d_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/glad/include)
        add_test(NAME motor_renderer3d_tests COMMAND motor_renderer3d_tests)

        add_executable(motor_world3d_rendering_tests tests/test_world3d_rendering.cpp)
        target_link_libraries(motor_world3d_rendering_tests PRIVATE motor SDL3::SDL3)
        target_include_directories(motor_world3d_rendering_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/glad/include)
        add_test(NAME motor_world3d_rendering_tests COMMAND motor_world3d_rendering_tests)
    endif()

    add_executable(motor_audio_tests tests/audio/test_audio.cpp src/Audio.cpp)
    target_include_directories(motor_audio_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/audio/fakes)
    target_compile_features(motor_audio_tests PRIVATE cxx_std_20)
    add_test(NAME motor_audio_tests COMMAND motor_audio_tests)

    if(MOTOR_BUILD_WINDOW)
        add_executable(motor_window_tests tests/test_window.cpp)
        target_link_libraries(motor_window_tests PRIVATE motor SDL3::SDL3)
        add_test(NAME motor_window_tests COMMAND motor_window_tests)
    endif()
endif()

if(MOTOR_BUILD_EXAMPLE)
    if(NOT MOTOR_BUILD_WINDOW OR NOT MOTOR_BUILD_AUDIO)
        message(FATAL_ERROR "motor_minimal_game requires MOTOR_BUILD_WINDOW and MOTOR_BUILD_AUDIO")
    endif()

    add_subdirectory(examples/minimal_2d)
endif()

if(MOTOR_BUILD_EXAMPLE_3D)
    if(NOT MOTOR_BUILD_WINDOW OR NOT MOTOR_BUILD_AUDIO)
        message(FATAL_ERROR "motor_minimal_game_3d requires MOTOR_BUILD_WINDOW and MOTOR_BUILD_AUDIO")
    endif()
    add_subdirectory(examples/minimal_3d)
endif()

if(MOTOR_BUILD_TESTS AND MOTOR_BUILD_WINDOW AND MOTOR_BUILD_AUDIO)
    add_executable(motor_public_header_tests tests/test_public_header.cpp)
    target_link_libraries(motor_public_header_tests PRIVATE motor)
    add_test(NAME motor_public_header_tests COMMAND motor_public_header_tests)
endif()
