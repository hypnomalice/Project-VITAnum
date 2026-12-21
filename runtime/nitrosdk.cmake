execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_sdk_build.py"
        "${CMAKE_CURRENT_BINARY_DIR}/sdk"
    RESULT_VARIABLE NITRO_GENERATION_RESULT)
if(NOT NITRO_GENERATION_RESULT EQUAL 0)
    message(FATAL_ERROR "The portable NitroSDK source lists could not be generated")
endif()
include("${CMAKE_CURRENT_BINARY_DIR}/sdk/sdk_sources.cmake")
file(GLOB NITRO_PATCHES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../patches/libntr/*.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${VITANUM_NITRO_DEFINITIONS}
    ${VITANUM_NITRO_PATCH_INPUTS}
    ${NITRO_PATCHES}
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_sdk_build.py"
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/apply_sdk_patches.py")
add_library(platinum_nitro STATIC ${VITANUM_NITRO_SOURCES})
set(ENET_ARCHIVE "${VITANUM_DEPENDENCY_PREFIX}/lib/libenet.a")
if(NOT EXISTS "${ENET_ARCHIVE}")
    message(FATAL_ERROR "Prepare the network dependency with tools/prepare_dependencies.py --network")
endif()
target_link_libraries(platinum_nitro PUBLIC platinum_fx pthread "${ENET_ARCHIVE}")
target_compile_options(platinum_nitro PRIVATE -fno-strict-aliasing -fno-toplevel-reorder)
target_include_directories(platinum_nitro BEFORE PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/compat"
    ${VITANUM_NITRO_INCLUDES}
    "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrwifi/include")
target_precompile_headers(platinum_nitro PRIVATE <nitro.h>)

set(VITANUM_REGISTER_BANKS "${CMAKE_CURRENT_BINARY_DIR}/include/vitanum_register_banks.inc")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_register_banks.py"
    "${VITANUM_REGISTER_BANKS}" RESULT_VARIABLE REGISTER_BANK_RESULT)
if(NOT REGISTER_BANK_RESULT EQUAL 0)
    message(FATAL_ERROR "The native G3 lookup register banks could not be prepared")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_register_banks.py"
    "${LIBNTR_ROOT}/include/simulator/simvariables.h"
    "${LIBNTR_ROOT}/include/nitro/hw/ARM9/ioreg_G3X.h")
add_library(platinum_registers STATIC platform/registers.c "${VITANUM_REGISTER_BANKS}")
target_link_libraries(platinum_registers PUBLIC platinum_fx)
target_compile_options(platinum_registers PRIVATE -fno-strict-aliasing -fno-toplevel-reorder)

add_library(platinum_runtime_util STATIC
    "${LIBNTR_ROOT}/libraries/sim/src/queue.c"
    "${LIBNTR_ROOT}/libraries/sim/src/sim_crc32.c")
target_link_libraries(platinum_runtime_util PUBLIC platinum_fx)
