add_library(vitanum_view STATIC
    "${CMAKE_CURRENT_LIST_DIR}/view.c"
    "${CMAKE_CURRENT_LIST_DIR}/battle_controls.c"
    "${CMAKE_CURRENT_LIST_DIR}/bag_controls.c"
    "${CMAKE_CURRENT_LIST_DIR}/menu_controls.c")
target_include_directories(vitanum_view PUBLIC "${CMAKE_CURRENT_LIST_DIR}")
