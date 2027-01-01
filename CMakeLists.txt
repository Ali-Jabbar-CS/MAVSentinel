cmake_minimum_required(VERSION 3.25...4.2)
project(MAVSentinel VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

enable_testing()

add_subdirectory(src)
add_subdirectory(apps)
add_subdirectory(tests)


option(MAVSENTINEL_BUILD_DASHBOARD "Build the graphical dashboard" ON)
if(MAVSENTINEL_BUILD_DASHBOARD)
    add_subdirectory(dashboard)
endif()
