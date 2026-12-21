execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_communication_build.py"
        "${CMAKE_CURRENT_BINARY_DIR}/communication"
    RESULT_VARIABLE COMMUNICATION_GENERATION_RESULT)
if(NOT COMMUNICATION_GENERATION_RESULT EQUAL 0)
    message(FATAL_ERROR "The original communication source lists could not be prepared")
endif()
include("${CMAKE_CURRENT_BINARY_DIR}/communication/communication_sources.cmake")
file(GLOB WIFI_PATCHES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../patches/libntrwifi/*.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${COMMUNICATION_DEFINITIONS} ${COMMUNICATION_PATCH_INPUTS} ${WIFI_PATCHES}
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/generate_communication_build.py"
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/apply_sdk_patches.py")
add_library(platinum_wifi STATIC ${WIFI_SOURCES})
add_library(platinum_dwc STATIC ${DWC_SOURCES})
add_library(platinum_voice STATIC ${VOICE_SOURCES})
foreach(COMM_TARGET platinum_wifi platinum_dwc platinum_voice)
    target_link_libraries(${COMM_TARGET} PUBLIC platinum_fx)
    target_compile_options(${COMM_TARGET} PRIVATE -fno-strict-aliasing -fno-toplevel-reorder)
    target_compile_definitions(${COMM_TARGET} PRIVATE SDK_CW_FORCE_EXPORT_SUPPORT SDK_CODE_X86 LINK_PPWLOBBY)
    target_include_directories(${COMM_TARGET} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrwifi/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrdwc/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrdwc/include/gs"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrdwc/include/base"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrsystem/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libvct/include")
endforeach()
foreach(COMPONENT cps soc ssl wcm)
    target_include_directories(platinum_wifi PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrwifi/libraries/${COMPONENT}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrwifi/libraries/${COMPONENT}/include")
endforeach()
target_link_libraries(platinum_dwc PUBLIC platinum_wifi platinum_nitrosystem)
foreach(COMPONENT ac account auth base bm nd nhttp)
    target_include_directories(platinum_dwc PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrdwc/libraries/${COMPONENT}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../engine/subprojects/libntrdwc/libraries/${COMPONENT}/include")
endforeach()
