set(VITAGL_ARCHIVE "${VITANUM_DEPENDENCY_PREFIX}/lib/libvitaGL.a")
if(NOT EXISTS "${VITAGL_ARCHIVE}")
    message(FATAL_ERROR "Prepare the graphics dependencies with tools/prepare_dependencies.py --graphics")
endif()
set(SIM_SOURCE "${LIBNTR_ROOT}/libraries/sim/src")
set(HANDLER_SOURCE "${SIM_SOURCE}/g3_handler.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${HANDLER_SOURCE}")
file(READ "${HANDLER_SOURCE}" HANDLER_CONTENT)
string(REPLACE "\r\n" "\n" HANDLER_CONTENT "${HANDLER_CONTENT}")
# The desktop GL debug marker is optional on macOS already. VitaGL has no
# KHR_debug marker API, so omit that marker while retaining all geometry work.
set(DEBUG_MARKER "#ifndef SDK_BUILD_OSX\n    glDebugMessageInsert(")
string(FIND "${HANDLER_CONTENT}" "${DEBUG_MARKER}" DEBUG_MARKER_POSITION)
if(DEBUG_MARKER_POSITION LESS 0)
    message(FATAL_ERROR "The pinned geometry handler's desktop debug marker changed")
endif()
string(REPLACE "${DEBUG_MARKER}"
    "#if !defined(SDK_BUILD_OSX) && !defined(SDK_BUILD_VITA)\n    glDebugMessageInsert("
    HANDLER_CONTENT "${HANDLER_CONTENT}")
set(VITA_HANDLER "${CMAKE_CURRENT_BINARY_DIR}/renderer/g3_handler.cpp")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/renderer")
set(PREVIOUS_HANDLER "")
if(EXISTS "${VITA_HANDLER}")
    file(READ "${VITA_HANDLER}" PREVIOUS_HANDLER)
endif()
if(NOT HANDLER_CONTENT STREQUAL PREVIOUS_HANDLER)
    file(WRITE "${VITA_HANDLER}" "${HANDLER_CONTENT}")
endif()
set(SHADER_SOURCE "${SIM_SOURCE}/sim_shaders.cpp")
if(VITANUM_BUILD_BOOT)
    set(SHADER_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/renderer/vita_shaders.cpp")
    execute_process(
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_vita_shaders.py" "${SHADER_SOURCE}"
        RESULT_VARIABLE SHADER_GENERATION_RESULT)
    if(NOT SHADER_GENERATION_RESULT EQUAL 0)
        message(FATAL_ERROR "The original game shader interfaces could not be adapted")
    endif()
    file(GLOB ORIGINAL_SHADERS CONFIGURE_DEPENDS "${SIM_SOURCE}/shaders/*.glsl")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ORIGINAL_SHADERS}
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders/g2_compositor_vita.glsl"
        "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_vita_shaders.py")
endif()
add_library(platinum_renderer STATIC
    "${SIM_SOURCE}/g3_draw.cpp"
    "${VITA_HANDLER}"
    "${SIM_SOURCE}/sim_g2.cpp"
    "${SHADER_SOURCE}")
target_compile_features(platinum_renderer PRIVATE cxx_std_17)
# Match the upstream GCC safeguards for the portable register implementation.
target_compile_options(platinum_renderer PRIVATE -fno-strict-aliasing -fno-toplevel-reorder)
target_include_directories(platinum_renderer BEFORE PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/compat"
    "${LIBNTR_ROOT}/libraries/sim/include")
target_link_libraries(platinum_renderer PUBLIC platinum_fx "${VITAGL_ARCHIVE}")
