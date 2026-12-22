# SPDX-License-Identifier: GPL-3.0-or-later
#
# RigTune: build of the engine, its tests, its tools and the app.
# See docs/ARCHITECTURE.md §7.

cmake_minimum_required(VERSION 3.24)

project(RigTune
    VERSION 0.1.0
    DESCRIPTION "Sound system measurement"
    LANGUAGES CXX)

# The name (open question 2, answered) and what follows from it
# (docs/DESIGN.md D77): APP_ID names the Linux executable, the settings and
# data folders, the log and the session format.
set(APP_NAME "RigTune" CACHE STRING "Application name, as shown")
set(APP_ID "rigtune" CACHE STRING "Application identifier: lower case, no spaces")
# Reverse-DNS identifier for the macOS bundle, the Linux desktop file and
# AppStream data, and the fork's repository for About ▸ Source code. Both
# wait for the fork's public URL (open question 10); example.org is
# reserved and stands in until then.
set(APP_BUNDLE_ID "org.example.RigTune" CACHE STRING "Reverse-DNS identifier (open question 10)")
set(APP_SOURCE_URL "" CACHE STRING "The fork's public repository URL (open question 10)")

option(APP_BUILD_TESTS "Build the tests" ON)
option(APP_BUILD_TOOLS "Build tools/offline-runner and tools/chart-gallery" ON)
option(APP_BUILD_UI "Build the chart components and the interface (needs Qt Quick)" ON)
option(APP_ENABLE_ASIO "Windows: build the ASIO backend from third_party/asiosdk" ON)
set(APP_SANITIZE "" CACHE STRING "Sanitizers: address;undefined or thread")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Network)
if(APP_BUILD_TESTS)
    find_package(Qt6 6.12 REQUIRED COMPONENTS Test)
endif()
if(APP_BUILD_UI)
    # GuiPrivate: the spectrogram's texture uploads changed rows through
    # QRhi, which Qt offers with a limited compatibility promise (app/charts).
    # QuickControls2: the Fusion style (DESIGN.md §9.1); Svg: the Lucide
    # icons (§10.1). QtQuick.Dialogs is a QML import, deployed with Qt.
    find_package(Qt6 6.12 REQUIRED COMPONENTS Quick Qml GuiPrivate QuickControls2 Svg)
    qt_standard_project_setup(REQUIRES 6.12)
    # Every QML module's build output goes to qml/<URI as a path>, so
    # qmllint and the QML tooling resolve imports such as App.Ui between
    # the modules (the executables load them from resources either way).
    set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/qml")
endif()

include(cmake/CompilerSettings.cmake)

add_subdirectory(engine)
if(APP_BUILD_UI)
    add_subdirectory(app)
endif()

if(APP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(APP_BUILD_TOOLS)
    add_subdirectory(tools/offline-runner)
    if(APP_BUILD_UI)
        add_subdirectory(tools/chart-gallery)
    endif()
endif()
