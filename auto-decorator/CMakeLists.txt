cmake_minimum_required(VERSION 3.25)
project(AutoDecorator VERSION 1.36.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

add_library(AutoDecorator SHARED src/main.cpp src/monster-finish.cpp)
target_include_directories(AutoDecorator PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../structure-library")
if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Set GEODE_SDK to the Geode SDK checkout")
endif()
add_subdirectory("$ENV{GEODE_SDK}" geode)
setup_geode_mod(AutoDecorator DONT_INSTALL)
