cmake_minimum_required(VERSION 3.20)
project(misalpav VERSION 0.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(misalpav
    src/main.cpp
    src/render/gpu_grid.cpp
)

find_program(GLSLC glslc REQUIRED)

set(SHADER_FILES
    card.vert
    card.frag
)

set(SHADER_OUTPUTS "")
foreach(SHADER IN LISTS SHADER_FILES)
    set(INPUT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER}")
    set(OUTPUT_PATH "${CMAKE_CURRENT_BINARY_DIR}/${SHADER}.spv")
    add_custom_command(
        OUTPUT "${OUTPUT_PATH}"
        COMMAND "${GLSLC}" "${INPUT_PATH}" -o "${OUTPUT_PATH}"
        DEPENDS "${INPUT_PATH}"
        COMMENT "Compiling ${SHADER}"
        VERBATIM
    )
    list(APPEND SHADER_OUTPUTS "${OUTPUT_PATH}")
endforeach()

add_custom_target(shaders ALL DEPENDS ${SHADER_OUTPUTS})
add_dependencies(misalpav shaders)

target_include_directories(misalpav PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
target_link_libraries(misalpav PRIVATE PkgConfig::SDL3)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(misalpav PRIVATE
        -Wall -Wextra -Wpedantic
        -Wshadow
        -Wconversion -Wsign-conversion
        -Wnon-virtual-dtor
        -Wundef
    )
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

option(ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)
if(ENABLE_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(misalpav PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(misalpav PRIVATE -fsanitize=address,undefined)
endif()

option(BUILD_FFMPEG "Enable FFmpeg-backed video decoding" OFF)
if(BUILD_FFMPEG)
    message(FATAL_ERROR "FFmpeg backend is not implemented yet in BP-1.")
else()
    message(STATUS "FFmpeg: OFF (stub mode)")
    target_compile_definitions(misalpav PRIVATE MISALPAV_HAS_FFMPEG=0)
endif()