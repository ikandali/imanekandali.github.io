cmake_minimum_required(VERSION 3.16)
project(bms_edge LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(bms_edge src/main.cpp)
target_include_directories(bms_edge PRIVATE src)
