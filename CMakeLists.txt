cmake_minimum_required(VERSION 3.24)
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
if(WIN32)
    set(USERHOME "$ENV{USERPROFILE}")
else()
    set(USERHOME "$ENV{HOME}")
endif()
if(EXISTS "${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake")
    include("${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake")
endif()
set(PICO_BOARD custom_rp2350b CACHE STRING "Board")
set(PICO_BOARD_HEADER_DIRS "${CMAKE_CURRENT_LIST_DIR}/boards")
include(pico_sdk_import.cmake)
project(doom_pico LANGUAGES C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
pico_sdk_init()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(DOOM_ENGINE "${PROJECT_SOURCE_DIR}/external/doomgeneric/doomgeneric")
if(NOT EXISTS "${DOOM_ENGINE}/doomgeneric.c")
    message(FATAL_ERROR "DoomGeneric is missing. Clone external/doomgeneric as described in README.md.")
endif()
include(engine_sources.cmake)
# Apply small, reviewable platform patches to generated copies of upstream files.
execute_process(COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/prepare_engine.py"
    "${DOOM_ENGINE}" "${CMAKE_CURRENT_BINARY_DIR}/generated" COMMAND_ERROR_IS_FATAL ANY)
foreach(patched_source i_system.c r_plane.c)
    list(REMOVE_ITEM DOOM_ENGINE_SOURCES "${DOOM_ENGINE}/${patched_source}")
    list(APPEND DOOM_ENGINE_SOURCES "${CMAKE_CURRENT_BINARY_DIR}/generated/${patched_source}")
endforeach()
add_library(doom_engine STATIC ${DOOM_ENGINE_SOURCES})
target_include_directories(doom_engine PUBLIC "${DOOM_ENGINE}" PRIVATE src)
target_compile_options(doom_engine PRIVATE -ffunction-sections -fdata-sections)
target_compile_definitions(doom_engine PRIVATE
    DOOMGENERIC_RESX=320 DOOMGENERIC_RESY=200
    malloc=doom_malloc calloc=doom_calloc realloc=doom_realloc free=doom_free)
target_compile_options(doom_engine PRIVATE -Wno-error=implicit-function-declaration)
# Board video implementation lives here so this repository builds on its own.
set(VIDEO_DIR "${PROJECT_SOURCE_DIR}/src/video")
add_executable(doom_pico src/platform.cpp src/psram.c src/heap.c src/wad.c "${VIDEO_DIR}/video.cpp")
target_include_directories(doom_pico PRIVATE src "${VIDEO_DIR}")
target_compile_definitions(doom_pico PRIVATE DOOMGENERIC_RESX=320 DOOMGENERIC_RESY=200 PICO_VIDEO_RGB565=1 PICO_STACK_SIZE=0x1000 PICO_CORE1_STACK_SIZE=0x800)
target_link_libraries(doom_pico PRIVATE doom_engine pico_stdlib pico_multicore hardware_dma hardware_clocks pico_sync m)
target_link_options(doom_pico PRIVATE -Wl,--wrap=I_ZoneBase -Wl,--wrap=M_FileExists -Wl,--wrap=M_MakeDirectory)
pico_enable_stdio_usb(doom_pico 1)
pico_enable_stdio_uart(doom_pico 0)
pico_add_extra_outputs(doom_pico)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/tools/prepare_engine.py"
    "${DOOM_ENGINE}/i_system.c" "${DOOM_ENGINE}/r_plane.c")
add_custom_target(doom_image
    COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/pack_wad.py"
    WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    DEPENDS doom_pico VERBATIM)
