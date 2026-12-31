cmake_minimum_required(VERSION 3.15)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(minimal_3d_game LANGUAGES CXX)
    add_subdirectory(external/motor motor-build)
endif()

add_executable(motor_minimal_game_3d main.cpp TerrainBenchmark.cpp)
target_link_libraries(motor_minimal_game_3d PRIVATE motor SDL3::SDL3)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(MOTOR_GLAD_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/external/motor/third_party/glad/include")
else()
    set(MOTOR_GLAD_INCLUDE "${CMAKE_SOURCE_DIR}/third_party/glad/include")
endif()
target_include_directories(motor_minimal_game_3d PRIVATE "${MOTOR_GLAD_INCLUDE}")
set_target_properties(motor_minimal_game_3d PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
add_custom_command(TARGET motor_minimal_game_3d POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:motor_minimal_game_3d>/assets")
