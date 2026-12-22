cmake_minimum_required(VERSION 3.22.1)
project(boots_android LANGUAGES CXX)

add_library(boots_android SHARED native_bridge.cpp)
target_compile_features(boots_android PRIVATE cxx_std_17)
target_compile_options(boots_android PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(boots_android PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../../../../../src)
