cmake_minimum_required(VERSION 3.16)
project(vitanum_host_tools LANGUAGES C CXX)

set(VITANUM_HOST_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/../../toolchain/host-target"
    CACHE PATH "Project-local headless SDL2 prefix")
find_package(SDL2 CONFIG REQUIRED PATHS "${VITANUM_HOST_PREFIX}/lib/cmake/SDL2" NO_DEFAULT_PATH)
add_subdirectory(../rom rom)
include(../assets.cmake)
include(../view.cmake)
include(../crypto.cmake)
add_executable(vitanum-rc4-check check_rc4_main.c)
target_link_libraries(vitanum-rc4-check PRIVATE vitanum_crypto)
add_executable(vitanum-view-check check_view_main.c)
target_link_libraries(vitanum-view-check PRIVATE vitanum_view)
add_executable(vitanum-check-rom check_rom_main.cpp)
target_link_libraries(vitanum-check-rom PRIVATE vitanum_rom)

add_executable(vitanum-import import_main.cpp)
target_compile_features(vitanum-import PRIVATE cxx_std_17)
target_compile_definitions(vitanum-import PRIVATE SDL_MAIN_HANDLED)
target_link_libraries(vitanum-import PRIVATE vitanum_assets)

find_package(PNG REQUIRED)
set(NITROGFX_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../engine/tools/nitrogfx")
add_executable(nitrogfx
    "${NITROGFX_ROOT}/main.c"
    "${NITROGFX_ROOT}/convert_png.c"
    "${NITROGFX_ROOT}/gfx.c"
    "${NITROGFX_ROOT}/jasc_pal.c"
    "${NITROGFX_ROOT}/lz.c"
    "${NITROGFX_ROOT}/rl.c"
    "${NITROGFX_ROOT}/util.c"
    "${NITROGFX_ROOT}/font.c"
    "${NITROGFX_ROOT}/huff.c"
    "${NITROGFX_ROOT}/json.c"
    "${NITROGFX_ROOT}/cJSON.c")
target_compile_definitions(nitrogfx PRIVATE _GNU_SOURCE=1)
target_link_libraries(nitrogfx PRIVATE PNG::PNG m)
