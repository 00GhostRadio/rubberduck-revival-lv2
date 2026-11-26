# LV2 instrument for Linux hosts (Zynthian / Jalv). Optional on macOS for smoke builds.

option(RD_BUILD_LV2 "Build the RubDuck LV2 instrument" ON)

if(NOT RD_BUILD_LV2)
    return()
endif()

include(FetchContent)
FetchContent_Declare(lv2
    GIT_REPOSITORY https://github.com/lv2/lv2.git
    GIT_TAG v1.18.10
    GIT_SHALLOW TRUE)
FetchContent_GetProperties(lv2)
if(NOT lv2_POPULATED)
    FetchContent_Populate(lv2)
endif()

add_library(rubduck_lv2 MODULE rubduck_lv2.cpp)
set_target_properties(rubduck_lv2 PROPERTIES
    PREFIX ""
    SUFFIX ".so"
    OUTPUT_NAME "rubduck"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lv2/rubduck.lv2"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lv2/rubduck.lv2")
target_include_directories(rubduck_lv2 PRIVATE
    "${lv2_SOURCE_DIR}/include"
    "${CMAKE_SOURCE_DIR}/core/include")
target_link_libraries(rubduck_lv2 PRIVATE rdcore)
target_compile_features(rubduck_lv2 PRIVATE cxx_std_17)
if(APPLE)
    target_link_options(rubduck_lv2 PRIVATE "-Wl,-undefined,dynamic_lookup")
endif()

# Bundle TTL next to the shared object.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/manifest.ttl
    ${CMAKE_BINARY_DIR}/lv2/rubduck.lv2/manifest.ttl COPYONLY)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/rubduck.ttl
    ${CMAKE_BINARY_DIR}/lv2/rubduck.lv2/rubduck.ttl COPYONLY)

install(DIRECTORY ${CMAKE_BINARY_DIR}/lv2/rubduck.lv2
    DESTINATION lib/lv2
    OPTIONAL)
