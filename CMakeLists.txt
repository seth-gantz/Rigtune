# SPDX-License-Identifier: GPL-3.0-or-later
#
# [APP NAME]: build of the engine, its tests and tools. The app joins in
# Phase 2-3. See docs/ARCHITECTURE.md §7.

cmake_minimum_required(VERSION 3.24)

project(app
    VERSION 0.1.0
    DESCRIPTION "Sound system measurement"
    LANGUAGES CXX)

set(APP_NAME "app" CACHE STRING "Application name (open question 2)")
set(APP_ID "app" CACHE STRING "Application identifier (open question 2)")

option(APP_BUILD_TESTS "Build the tests" ON)
option(APP_BUILD_TOOLS "Build tools/offline-runner" ON)
option(APP_ENABLE_ASIO "Windows: build the ASIO backend from third_party/asiosdk" ON)
option(APP_WARNINGS_AS_ERRORS "Treat warnings in new code as errors" OFF)
set(APP_SANITIZE "" CACHE STRING "Sanitizers: address;undefined or thread")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Network Qml)
if(APP_BUILD_TESTS)
    find_package(Qt6 6.12 REQUIRED COMPONENTS Test)
endif()

include(cmake/CompilerSettings.cmake)

add_subdirectory(engine)

if(APP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(APP_BUILD_TOOLS)
    add_subdirectory(tools/offline-runner)
endif()
