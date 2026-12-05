set(VITANUM_RUNTIME_ROOT "${CMAKE_CURRENT_LIST_DIR}")
add_library(vitanum_assets STATIC
    "${VITANUM_RUNTIME_ROOT}/assets.cpp"
    "${VITANUM_RUNTIME_ROOT}/../engine/src/port/rom_import.cpp")
target_compile_features(vitanum_assets PRIVATE cxx_std_17)
target_include_directories(vitanum_assets PUBLIC "${VITANUM_RUNTIME_ROOT}")
target_include_directories(vitanum_assets PRIVATE
    "${VITANUM_RUNTIME_ROOT}/../engine/include"
    "${VITANUM_RUNTIME_ROOT}/../engine/src/port")
target_link_libraries(vitanum_assets PUBLIC vitanum_rom SDL2::SDL2-static pthread)
