foreach(REQUIRED_OPTION VITANUM_BUILD_GAME_CORE VITANUM_BUILD_SDK VITANUM_BUILD_GAME_SUPPORT VITANUM_BUILD_RENDERER)
    if(NOT ${REQUIRED_OPTION})
        message(FATAL_ERROR "Native boot requires ${REQUIRED_OPTION}")
    endif()
endforeach()
include(communication.cmake)
enable_language(ASM)
add_library(platinum_trainer_ai STATIC "${CMAKE_CURRENT_SOURCE_DIR}/../engine/src/battle/trainer_ai/script.s")
target_compile_options(platinum_trainer_ai PRIVATE -x assembler-with-cpp)
target_include_directories(platinum_trainer_ai PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../engine/asm"
    "${CMAKE_CURRENT_SOURCE_DIR}/../engine/include" "${CMAKE_CURRENT_BINARY_DIR}/game")
target_link_libraries(platinum_trainer_ai PRIVATE platinum_fx)
set(FRONTEND_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/frontend/vita_frontend.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_frontend_build.py"
    "${LIBNTR_ROOT}/libraries/sim/src/sim_main.cpp")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_frontend_build.py" "${FRONTEND_SOURCE}"
    RESULT_VARIABLE FRONTEND_GENERATION_RESULT)
if(NOT FRONTEND_GENERATION_RESULT EQUAL 0)
    message(FATAL_ERROR "The original renderer frontend could not be prepared")
endif()
add_library(platinum_frontend STATIC
    "${FRONTEND_SOURCE}" platform/vita_platform.c platform/card_backup.c
    "${LIBNTR_ROOT}/libraries/sim/src/config/ini.c"
    "${LIBNTR_ROOT}/libraries/sim/src/config/sim_config.c"
    "${LIBNTR_ROOT}/libraries/sim/src/sim_debug.cpp"
    "${LIBNTR_ROOT}/libraries/sim/src/sim_net.cpp")
target_link_libraries(platinum_frontend PUBLIC platinum_fx vitanum_view)
target_compile_features(platinum_frontend PRIVATE cxx_std_17)
target_compile_options(platinum_frontend PRIVATE -fno-strict-aliasing -fno-toplevel-reorder)
target_include_directories(platinum_frontend BEFORE PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/compat" "${CMAKE_CURRENT_SOURCE_DIR}/platform"
    "${CMAKE_CURRENT_SOURCE_DIR}" "${LIBNTR_ROOT}/libraries/sim/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrwifi/include")

add_executable(vitanum platform/vita_main.cpp)
get_target_property(RESIDENT_GAME_SOURCES platinum_game SOURCES)
list(FILTER RESIDENT_GAME_SOURCES EXCLUDE REGEX "/src/game_overlay\\.c$")
set_property(TARGET platinum_game PROPERTY SOURCES "${RESIDENT_GAME_SOURCES}")
add_library(platinum_game_hooks STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/../engine/src/port/debug_field.c"
    platform/mod_compat.c platform/resident_overlays.c
    platform/first_run.c platform/qol_runtime.c platform/dev_menu.c platform/qa_game.c platform/qa_battle.c platform/battle_view.c first_run_settings.c)
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/../engine/src/battle/battle_subscreen.c"
    APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}")
set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/../engine/src/applications/bag/main.c"
    APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}")
foreach(MENU_SOURCE applications/party_menu/main.c applications/pokemon_summary_screen/main.c applications/pokemon_summary_screen/subscreen.c)
    set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/../engine/src/${MENU_SOURCE}"
        APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}")
endforeach()
get_target_property(GAME_INCLUDE_DIRS platinum_game INCLUDE_DIRECTORIES)
get_target_property(GAME_COMPILE_DEFINITIONS platinum_game COMPILE_DEFINITIONS)
target_include_directories(platinum_game_hooks PRIVATE ${GAME_INCLUDE_DIRS} "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(platinum_game_hooks PRIVATE ${GAME_COMPILE_DEFINITIONS})
target_link_libraries(platinum_game_hooks PUBLIC platinum_fx)
target_compile_features(vitanum PRIVATE cxx_std_17)
target_compile_options(vitanum PRIVATE -fno-strict-aliasing -fno-toplevel-reorder)
target_link_options(vitanum PRIVATE "-Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/vitanum.map")
target_link_options(vitanum PRIVATE "-Wl,-T,${CMAKE_CURRENT_SOURCE_DIR}/sce_gap.ld")
set_property(TARGET vitanum APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/sce_gap.ld")
target_include_directories(vitanum PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/platform")
target_link_libraries(vitanum PRIVATE platinum_game
    "-Wl,--start-group"
    platinum_frontend platinum_registers platinum_runtime_util platinum_game_support
    platinum_game_hooks platinum_trainer_ai platinum_dwc platinum_wifi platinum_voice
    platinum_nitro platinum_nitrosystem platinum_renderer platinum_audio platinum_fx
    vitanum_assets vitanum_crypto vitanum_view
    "${VITANUM_DEPENDENCY_PREFIX}/lib/libvitaGL.a"
    "${VITANUM_DEPENDENCY_PREFIX}/lib/libvitashark.a"
    "${VITANUM_DEPENDENCY_PREFIX}/lib/libSceShaccCgExt.a"
    "${VITANUM_DEPENDENCY_PREFIX}/lib/libmathneon.a"
    "${VITANUM_DEPENDENCY_PREFIX}/lib/libenet.a"
    SDL2::SDL2-static pthread z m
    "-Wl,--end-group"
    taihen_stub SceShaccCg_stub SceKernelDmacMgr_stub SceNet_stub SceNetCtl_stub)

include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
vita_create_self(eboot.bin vitanum UNSAFE)
vita_create_vpk(vitanum-boot.vpk VITANUM01 eboot.bin
    VERSION 00.02 NAME "Project VITAnum (Boot Test)")
