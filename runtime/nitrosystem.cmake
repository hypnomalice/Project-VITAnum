# These upstream source lists contain only portable C sources, without platform
# branches. Read them directly so the Vita target follows the pinned revision.
set(NITROSYSTEM_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrsystem")
set(NITROSYSTEM_SOURCES)
set(NITROSYSTEM_PRIVATE_INCLUDES)
set(NITROSYSTEM_OPT_DIR "${CMAKE_CURRENT_BINARY_DIR}/nitrosystem")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_nitrosystem_opt.py"
    "${NITROSYSTEM_ROOT}/libraries/g3d/src/gecom.c"
    "${NITROSYSTEM_ROOT}/libraries/g3d/src/sbc.c")
execute_process(COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_nitrosystem_opt.py"
    "${NITROSYSTEM_OPT_DIR}" RESULT_VARIABLE NITROSYSTEM_OPT_RESULT)
if(NOT NITROSYSTEM_OPT_RESULT EQUAL 0)
    message(FATAL_ERROR "Failed to generate Vita-optimized libntrsystem sources")
endif()
foreach(COMPONENT fnd g2d g3d gfd mcs snd)
    set(SOURCE_LIST "${NITROSYSTEM_ROOT}/libraries/${COMPONENT}/src/meson.build")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SOURCE_LIST}")
    file(READ "${SOURCE_LIST}" SOURCE_DEFINITION)
    string(REGEX MATCHALL "'[^']+\\.c'" COMPONENT_SOURCES "${SOURCE_DEFINITION}")
    foreach(SOURCE ${COMPONENT_SOURCES})
        string(REPLACE "'" "" SOURCE "${SOURCE}")
        if(COMPONENT STREQUAL "g3d" AND (SOURCE STREQUAL "gecom.c" OR SOURCE STREQUAL "sbc.c"))
            list(APPEND NITROSYSTEM_SOURCES "${NITROSYSTEM_OPT_DIR}/${SOURCE}")
        else()
            list(APPEND NITROSYSTEM_SOURCES "${NITROSYSTEM_ROOT}/libraries/${COMPONENT}/src/${SOURCE}")
        endif()
    endforeach()
    if(EXISTS "${NITROSYSTEM_ROOT}/libraries/${COMPONENT}/include")
        list(APPEND NITROSYSTEM_PRIVATE_INCLUDES "${NITROSYSTEM_ROOT}/libraries/${COMPONENT}/include")
    endif()
endforeach()
add_library(platinum_nitrosystem STATIC ${NITROSYSTEM_SOURCES})
target_link_libraries(platinum_nitrosystem PUBLIC platinum_fx)
target_include_directories(platinum_nitrosystem PUBLIC "${NITROSYSTEM_ROOT}/include")
target_include_directories(platinum_nitrosystem PRIVATE ${NITROSYSTEM_PRIVATE_INCLUDES})
