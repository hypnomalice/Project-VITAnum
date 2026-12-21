set(GAME_ENGINE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../engine")
if(NOT VITANUM_BUILD_GAME_CORE)
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_game_build.py"
            "${CMAKE_CURRENT_BINARY_DIR}/game"
        RESULT_VARIABLE SUPPORT_GENERATION_RESULT)
    if(NOT SUPPORT_GENERATION_RESULT EQUAL 0)
        message(FATAL_ERROR "Could not prepare the original game helper headers")
    endif()
endif()
set(GAME_SUPPORT_SOURCES
    "${GAME_ENGINE_ROOT}/lib/crypto/src/sign.c"
    "${GAME_ENGINE_ROOT}/lib/crypto/src/bignum.c"
    "${GAME_ENGINE_ROOT}/lib/crypto/src/util.c")
foreach(DEFINITION
    lib/gds/meson.build lib/spl/meson.build
    lib/ppwlobby/libraries/enc/meson.build
    lib/ppwlobby/libraries/ilobby/meson.build
    lib/ppwlobby/libraries/ppwlobby/meson.build)
    set(DEFINITION_PATH "${GAME_ENGINE_ROOT}/${DEFINITION}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${DEFINITION_PATH}")
    file(READ "${DEFINITION_PATH}" DEFINITION_CONTENT)
    string(REGEX MATCHALL "'[^']+\\.(c|cpp)'" SUPPORT_FILES "${DEFINITION_CONTENT}")
    get_filename_component(COMPONENT_ROOT "${DEFINITION_PATH}" DIRECTORY)
    foreach(SOURCE ${SUPPORT_FILES})
        string(REPLACE "'" "" SOURCE "${SOURCE}")
        list(APPEND GAME_SUPPORT_SOURCES "${COMPONENT_ROOT}/${SOURCE}")
    endforeach()
endforeach()
list(REMOVE_DUPLICATES GAME_SUPPORT_SOURCES)
add_library(platinum_game_support STATIC ${GAME_SUPPORT_SOURCES})
target_link_libraries(platinum_game_support PUBLIC platinum_fx platinum_nitrosystem vitanum_crypto)
target_compile_definitions(platinum_game_support PRIVATE
    POKEPLATINUM_GENERATED_ENUM POKEPLATINUM_REVISION=1
    PM_KEEP_ASSERTS GAME_VERSION=VERSION_PLATINUM GAME_LANGUAGE=LANGUAGE_ENGLISH)
target_compile_definitions(platinum_game_support PUBLIC LINK_PPWLOBBY)
target_include_directories(platinum_game_support PRIVATE
    "${GAME_ENGINE_ROOT}" "${GAME_ENGINE_ROOT}/include" "${GAME_ENGINE_ROOT}/include/res"
    "${CMAKE_CURRENT_BINARY_DIR}/game" "${CMAKE_CURRENT_BINARY_DIR}/game/generated"
    "${GAME_ENGINE_ROOT}/lib/gds/include" "${GAME_ENGINE_ROOT}/lib/spl/include"
    "${GAME_ENGINE_ROOT}/lib/ppwlobby/include"
    "${GAME_ENGINE_ROOT}/subprojects/libntrwifi/include"
    "${GAME_ENGINE_ROOT}/subprojects/libntrdwc/include"
    "${GAME_ENGINE_ROOT}/subprojects/libntrdwc/include/gs"
    "${GAME_ENGINE_ROOT}/subprojects/libntrdwc/include/base"
    "${GAME_ENGINE_ROOT}/subprojects/libvct/include")
# The original lobby sources target C++03; keep that dialect local to them.
set_target_properties(platinum_game_support PROPERTIES CXX_STANDARD 98 CXX_STANDARD_REQUIRED YES)
target_compile_options(platinum_game_support PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-fpermissive>")
target_precompile_headers(platinum_game_support PRIVATE
    "$<$<COMPILE_LANGUAGE:C>:${GAME_ENGINE_ROOT}/include/pch/global_pch.h>")
