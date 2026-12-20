# SPDX-License-Identifier: GPL-3.0-or-later
#
# Offline runner against the Qt 6 engine (README.md). It links its own
# audio::Client (fakeclient.cpp) in place of engine_audio, so it links
# engine_core only. client.h is listed so that AUTOMOC generates the Client
# meta-object here.

add_executable(offline-runner
    main.cpp
    fakeclient.cpp
    fakeclient.h
    wavreader.cpp
    wavreader.h
    ${PROJECT_SOURCE_DIR}/engine/audio/client.h)
target_include_directories(offline-runner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(offline-runner PRIVATE engine_core)
app_new_code_warnings(offline-runner)
