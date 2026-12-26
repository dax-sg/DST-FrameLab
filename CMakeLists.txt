cmake_minimum_required(VERSION 3.20)
project(FrameLab LANGUAGES C CXX)
if(NOT MINGW OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Select MinGW-w64 x64 gcc/g++ and Ninja.")
endif()
find_program(FL_ZIG zig REQUIRED)
option(FL_LOADING_TESTS "Build independent tests for the RAM loader" OFF)
if(FL_LOADING_TESTS)
  enable_testing()
endif()
add_custom_target(check_lua ALL
    COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_SOURCE_DIR}/tools/compose.cmake"
    COMMENT "Checking both FrameLab deployment controllers" VERBATIM)
add_subdirectory(loading)
