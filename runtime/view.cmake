add_library(vitanum_view STATIC
    "${CMAKE_CURRENT_LIST_DIR}/view.c")
target_include_directories(vitanum_view PUBLIC "${CMAKE_CURRENT_LIST_DIR}")
