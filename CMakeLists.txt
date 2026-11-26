cmake_minimum_required(VERSION 3.16)
project(fleet LANGUAGES CXX)

add_executable(dz2 dz2.cpp)
set_target_properties(dz2 PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)
