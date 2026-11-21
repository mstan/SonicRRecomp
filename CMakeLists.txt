cmake_minimum_required(VERSION 3.16)
project(SonicRRecomp LANGUAGES C CXX)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/saturnllr/CMakeLists.txt")
    message(FATAL_ERROR "Initialize the saturnllr engine and its SH-2 submodule.")
endif()
add_subdirectory(saturnllr)

if(TARGET saturn-bios)
    set_target_properties(saturn-bios PROPERTIES OUTPUT_NAME sonic-r)
    target_compile_definitions(saturn-bios PRIVATE SATURNLLR_TITLE_NAME="Sonic R" SATURNLLR_REQUIRE_DISC)
    add_custom_target(sonic-r-runtime DEPENDS saturn-bios)
endif()

add_executable(sonic-r-inputs src/inputs.cpp)
target_link_libraries(sonic-r-inputs PRIVATE saturnllr::disc)
