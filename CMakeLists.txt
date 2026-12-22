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
# The fork's repository (open question 10, answered), for About ▸ Source
# code, and the reverse-DNS identifier that follows from it (D77): the
# macOS bundle's as it is; on Linux (desktop file, AppStream, icon) with
# "_" for "-", as AppStream asks, while macOS allows no "_".
set(APP_SOURCE_URL "https://github.com/seth-gantz/Rigtune" CACHE STRING "The fork's public repository URL")
set(APP_BUNDLE_ID "io.github.seth-gantz.RigTune" CACHE STRING "Reverse-DNS identifier (macOS form)")
string(REPLACE "-" "_" APP_LINUX_ID "${APP_BUNDLE_ID}")
# The commit, for About's version line; the release workflow sets it
set(APP_COMMIT "" CACHE STRING "Short commit ID shown in About (optional)")

option(APP_BUILD_TESTS "Build the tests" ON)
option(APP_BUILD_TOOLS "Build tools/offline-runner, tools/chart-gallery and tools/icon-render" ON)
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
include(cmake/Notices.cmake)

# The ASIO backend, as engine/CMakeLists.txt builds it
if(WIN32 AND APP_ENABLE_ASIO)
    set(APP_WITH_ASIO TRUE)
else()
    set(APP_WITH_ASIO FALSE)
endif()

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
        add_subdirectory(tools/icon-render)
    endif()
endif()
