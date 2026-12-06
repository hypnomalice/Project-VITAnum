set(VITANUM_RUNTIME_ROOT "${CMAKE_CURRENT_LIST_DIR}")
set(VITANUM_CACHED_IMPORT "${CMAKE_CURRENT_BINARY_DIR}/assets/rom_import_cached.cpp")
execute_process(COMMAND "${Python3_EXECUTABLE}"
    "${VITANUM_RUNTIME_ROOT}/../tools/generate_asset_cache_build.py" "${VITANUM_CACHED_IMPORT}"
    RESULT_VARIABLE VITANUM_IMPORT_GENERATED)
if(NOT VITANUM_IMPORT_GENERATED EQUAL 0)
    message(FATAL_ERROR "Could not prepare verified asset reuse")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${VITANUM_RUNTIME_ROOT}/../tools/generate_asset_cache_build.py"
    "${VITANUM_RUNTIME_ROOT}/../engine/src/port/rom_import.cpp")
add_library(vitanum_assets STATIC
    "${VITANUM_RUNTIME_ROOT}/assets.cpp"
    "${VITANUM_CACHED_IMPORT}")
target_compile_features(vitanum_assets PRIVATE cxx_std_17)
target_include_directories(vitanum_assets PUBLIC "${VITANUM_RUNTIME_ROOT}")
target_include_directories(vitanum_assets PRIVATE
    "${VITANUM_RUNTIME_ROOT}/../engine/include"
    "${VITANUM_RUNTIME_ROOT}/../engine/src/port")
target_link_libraries(vitanum_assets PUBLIC vitanum_rom SDL2::SDL2-static pthread)
