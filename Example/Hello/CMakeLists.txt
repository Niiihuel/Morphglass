# Created by niihuel on 2026/12/26.
# Copyright (c) 2026 niihuel. All rights reserved.

# The smallest application of the desktop: how a project of its own uses Morphglass. An application elsewhere
# replaces add_subdirectory with FetchContent; see the README.
cmake_minimum_required(VERSION 3.21)
project(Hello LANGUAGES CXX)

set(MORPHGLASS_BUILD_SDL ON)
add_subdirectory(../.. morphglass EXCLUDE_FROM_ALL)

add_executable(Hello main.cpp)
target_link_libraries(Hello PRIVATE Morphglass::SDL)
morphglass_add_system_resources(Hello)
