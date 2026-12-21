# SPDX-License-Identifier: GPL-3.0-or-later
#
# The interface (docs/ARCHITECTURE.md §1):
#   charts/      chart items in C++ (App.Charts)
#   persistence/ and platform/: settings, session files, presets, CPU use
#                (app_services, no QML)
#   viewmodels/  everything QML talks to (App.ViewModels)
#   ui/          the QML (App.Ui)
#   main.cpp     the executable

add_subdirectory(charts)

add_library(app_services STATIC
    persistence/presetstore.cpp persistence/presetstore.h
    persistence/sessionfile.cpp persistence/sessionfile.h
    persistence/settings.cpp persistence/settings.h
    platform/cpumeter.cpp platform/cpumeter.h
)
target_include_directories(app_services PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(app_services PUBLIC
    APP_ID="${APP_ID}"
    APP_NAME="${APP_NAME}"
    APP_VERSION="${PROJECT_VERSION}")
target_link_libraries(app_services PUBLIC Qt6::Core)
app_warnings(app_services)

add_subdirectory(viewmodels)
add_subdirectory(ui)
