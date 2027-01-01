cmake_minimum_required(VERSION 3.16)
project(vitanum_runtime LANGUAGES C CXX)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_subdirectory(rom)
include(view.cmake)

set(VITANUM_DEPENDENCY_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/../toolchain/target"
    CACHE PATH "Project-local Vita libraries")
find_package(SDL2 CONFIG REQUIRED PATHS "${VITANUM_DEPENDENCY_PREFIX}/lib/cmake/SDL2" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)


set(LIBNTR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntr")
set(SDK_OVERRIDE_ROOT "${CMAKE_CURRENT_BINARY_DIR}/sdk/patched")
file(GLOB SDK_COMPAT_PATCHES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../patches/libntr/*.patch")
file(GLOB SDK_BASE_PATCHES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../patches/libntr-base/*.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SDK_COMPAT_PATCHES} ${SDK_BASE_PATCHES}
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/apply_libntr_base.py"
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/apply_sdk_patches.py"
    "${LIBNTR_ROOT}/include/nitro/snd/common/bank.h")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/apply_sdk_patches.py"
    "${SDK_OVERRIDE_ROOT}" RESULT_VARIABLE SDK_COMPAT_RESULT)
if(NOT SDK_COMPAT_RESULT EQUAL 0)
    message(FATAL_ERROR "The Vita SDK compatibility overrides could not be prepared")
endif()
set(FX_CONSTANTS "${CMAKE_CURRENT_BINARY_DIR}/include/nitro/fx/fx_const.h")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/include/nitro/fx")
add_custom_command(
    OUTPUT "${FX_CONSTANTS}"
    COMMAND "${Python3_EXECUTABLE}" "${LIBNTR_ROOT}/gen/nitro/fx/gen_fx_const.py"
        "${LIBNTR_ROOT}/gen/nitro/fx/fx_const.csv" "${FX_CONSTANTS}"
    DEPENDS "${LIBNTR_ROOT}/gen/nitro/fx/gen_fx_const.py" "${LIBNTR_ROOT}/gen/nitro/fx/fx_const.csv"
    VERBATIM)

add_library(platinum_fx STATIC
    "${FX_CONSTANTS}"
    abi.c
    "${LIBNTR_ROOT}/libraries/fx/src/fx_sincos.c"
    "${SDK_OVERRIDE_ROOT}/libraries/fx/src/fx_mtx22.c"
    "${LIBNTR_ROOT}/libraries/fx/src/fx_mtx33.c"
    "${SDK_OVERRIDE_ROOT}/libraries/fx/src/fx_mtx43.c"
    "${SDK_OVERRIDE_ROOT}/libraries/fx/src/fx_mtx44.c"
    "${LIBNTR_ROOT}/libraries/fx/src/fx_cp.c"
    "${LIBNTR_ROOT}/libraries/fx/src/fx_vec.c"
    "${LIBNTR_ROOT}/libraries/fx/src/fx_trig.c"
    "${LIBNTR_ROOT}/libraries/fx/src/fx_atan.c"
    "${LIBNTR_ROOT}/libraries/fx/src/fx_atanidx.c"
    "${LIBNTR_ROOT}/libraries/fx/src/fx.c"
    "${LIBNTR_ROOT}/libraries/fx/src/fx_asinacosidx.c")
target_compile_features(platinum_fx PRIVATE c_std_11)
# The original game/SDK was built with 32-bit enums. VitaSDK defaults to
# compact enums, which would silently change resource and state layouts.
target_compile_options(platinum_fx PUBLIC -fno-short-enums -fsigned-char)
target_compile_options(platinum_fx PUBLIC
    "$<$<COMPILE_LANGUAGE:C,CXX>:-include>"
    "$<$<COMPILE_LANGUAGE:C,CXX>:${SDK_OVERRIDE_ROOT}/vitanum_sdk_overrides.h>")
# libntr currently uses SDK_X86 to select the portable simulator implementation.
# VitaSDK chooses the actual ARMv7 instructions and calling convention.
target_compile_definitions(platinum_fx PUBLIC
    SDK_PORT SDK_X86 SDK_TS SDK_4M SDK_FINALROM NNS_FINALROM _NITRO SDK_BUILD_VITA SDK_VERSION_MAJOR=4)
target_include_directories(platinum_fx PUBLIC
    "${SDK_OVERRIDE_ROOT}/include"
    "${LIBNTR_ROOT}/include"
    "${CMAKE_CURRENT_BINARY_DIR}/include"
    "${VITANUM_DEPENDENCY_PREFIX}/include")
target_precompile_headers(platinum_fx PRIVATE <nitro.h>)
target_link_libraries(platinum_fx PUBLIC SDL2::SDL2-static)

option(VITANUM_BUILD_SDK "Compile the remaining portable NitroSDK system libraries" OFF)
option(VITANUM_BUILD_GAME_SUPPORT "Compile the original particle, crypto, and lobby libraries" OFF)
if(VITANUM_BUILD_SDK)
    include(nitrosdk.cmake)
endif()
if(VITANUM_BUILD_SDK OR VITANUM_BUILD_GAME_SUPPORT)
    include(crypto.cmake)
endif()

include(nitrosystem.cmake)

add_library(platinum_audio STATIC
    "${SDK_OVERRIDE_ROOT}/libraries/sim/src/sim_audio.cpp"
    "${LIBNTR_ROOT}/libraries/sim/src/blip-buf/blip_buf.c"
    platform/custom_bgm.c)
target_compile_features(platinum_audio PRIVATE cxx_std_17)
target_compile_options(platinum_audio PRIVATE -fno-strict-aliasing -fno-toplevel-reorder)
target_include_directories(platinum_audio PRIVATE
    "${LIBNTR_ROOT}/libraries/sim/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/platform")
target_link_libraries(platinum_audio PUBLIC platinum_fx)

option(VITANUM_BUILD_LINK_CHECKS "Link command-line ROM tools as ARM ELF files without running them" OFF)
if(VITANUM_BUILD_LINK_CHECKS)
    add_executable(vitanum-rom-linkcheck host/check_rom_main.cpp)
    target_link_libraries(vitanum-rom-linkcheck PRIVATE vitanum_rom)
    add_executable(vitanum-import-linkcheck host/import_main.cpp)
    target_link_libraries(vitanum-import-linkcheck PRIVATE vitanum_assets)
endif()

option(VITANUM_BUILD_RENDERER "Compile the original renderer against VitaGL" OFF)
if(VITANUM_BUILD_RENDERER)
    include(renderer.cmake)
endif()

option(VITANUM_BUILD_GAME_CORE "Compile the original game logic for Vita" ON)
if(VITANUM_BUILD_GAME_CORE)
    file(GLOB CONSTANT_INPUTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../engine/generated/*.txt")
    file(GLOB ENGINE_PATCHES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../patches/*.patch")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${CONSTANT_INPUTS}
        ${ENGINE_PATCHES}
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/generated/meson.build"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/src/meson.build"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/VERSION.txt"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/mods/mod_loader/embed_icon.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/mods/mod_loader/res/graphics/start_menu/icon.png"
        "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_game_build.py")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../tools/apply_engine_patches.py")
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_game_build.py"
            "${CMAKE_CURRENT_BINARY_DIR}/game"
        RESULT_VARIABLE GAME_GENERATION_RESULT)
    if(NOT GAME_GENERATION_RESULT EQUAL 0)
        message(FATAL_ERROR "The upstream game constants could not be generated")
    endif()
    include("${CMAKE_CURRENT_BINARY_DIR}/game/game_sources.cmake")
    add_library(platinum_game OBJECT ${VITANUM_GAME_SOURCES})
    target_link_libraries(platinum_game PRIVATE platinum_fx)
    target_compile_definitions(platinum_game PRIVATE
        POKEPLATINUM_GENERATED_ENUM POKEPLATINUM_REVISION=1
        PM_KEEP_ASSERTS GAME_VERSION=VERSION_PLATINUM GAME_LANGUAGE=LANGUAGE_ENGLISH
        LINK_PPWLOBBY)
    target_include_directories(platinum_game PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/include/res"
        "${CMAKE_CURRENT_BINARY_DIR}/game"
        "${CMAKE_CURRENT_BINARY_DIR}/game/generated"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrsystem/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrwifi/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrdwc/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrdwc/include/gs"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrdwc/include/base"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libvct/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/lib/crypto/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/lib/gds/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/lib/spl/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/lib/ppwlobby/include")
    target_precompile_headers(platinum_game PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../engine/include/pch/global_pch.h")
endif()

# Generate the importer after the verified engine patches have been applied.
include(assets.cmake)

if(VITANUM_BUILD_GAME_SUPPORT)
    include(game_support.cmake)
endif()

option(VITANUM_BUILD_BOOT "Build the native game startup and experimental boot-test VPK" OFF)
if(VITANUM_BUILD_BOOT)
    include(boot.cmake)
endif()

# Common and optional SDK targets share compatibility-patch inputs. Ninja's
# generated missing-input rules require each path to appear only once.
get_property(VITA_CONFIGURE_INPUT_PATHS DIRECTORY PROPERTY CMAKE_CONFIGURE_DEPENDS)
set(VITA_CONFIGURE_INPUTS)
foreach(VITA_INPUT IN LISTS VITA_CONFIGURE_INPUT_PATHS)
    get_filename_component(VITA_INPUT_ABSOLUTE "${VITA_INPUT}" ABSOLUTE)
    list(APPEND VITA_CONFIGURE_INPUTS "${VITA_INPUT_ABSOLUTE}")
endforeach()
list(REMOVE_DUPLICATES VITA_CONFIGURE_INPUTS)
set_property(DIRECTORY PROPERTY CMAKE_CONFIGURE_DEPENDS ${VITA_CONFIGURE_INPUTS})
