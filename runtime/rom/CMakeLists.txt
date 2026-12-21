find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(PROFILE_JSON "${CMAKE_CURRENT_SOURCE_DIR}/../supported_roms.json")
set(PROFILE_GENERATOR "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/generate_rom_profile.py")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROFILE_JSON}" "${PROFILE_GENERATOR}")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${PROFILE_GENERATOR}" "${PROFILE_JSON}"
        "${CMAKE_CURRENT_BINARY_DIR}/supported_rom.h"
    RESULT_VARIABLE PROFILE_RESULT)
if(NOT PROFILE_RESULT EQUAL 0)
    message(FATAL_ERROR "Could not generate the native ROM compatibility profile")
endif()

add_library(vitanum_rom STATIC rom.cpp)
target_compile_features(vitanum_rom PRIVATE cxx_std_11)
target_include_directories(vitanum_rom PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(vitanum_rom PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../toolchain/PicoSHA2")
