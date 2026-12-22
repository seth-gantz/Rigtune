# SPDX-License-Identifier: GPL-3.0-or-later
#
# The interface (docs/ARCHITECTURE.md §1):
#   charts/      chart items in C++ (App.Charts)
#   persistence/ and platform/: settings, session files, presets, CPU use
#                (app_services, no QML)
#   benchmark/   the --benchmark probe (app_benchmark)
#   viewmodels/  everything QML talks to (App.ViewModels)
#   ui/          the QML (App.Ui)
#   main.cpp     the executable

add_subdirectory(charts)

add_library(app_services STATIC
    persistence/importfile.cpp persistence/importfile.h
    persistence/osmfile.cpp persistence/osmfile.h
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
# engine: the OSM file check knows its enums (persistence/osmfile.cpp)
target_link_libraries(app_services PUBLIC Qt6::Core PRIVATE engine)
app_warnings(app_services)

add_subdirectory(viewmodels)
add_subdirectory(ui)

# --benchmark (PLAN.md §2.4, §3.3), for the app and chart-gallery
add_library(app_benchmark STATIC benchmark/benchmark.cpp benchmark/benchmark.h)
target_include_directories(app_benchmark PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/benchmark)
target_link_libraries(app_benchmark PUBLIC app_charts Qt6::Quick
    PRIVATE Qt6::GuiPrivate)    # QRhi, for the adapter name
app_warnings(app_benchmark)

# The app. It registers only view models and chart items (ARCHITECTURE T1):
# the QML modules App.ViewModels, App.Charts and App.Ui, compiled ahead of
# time by qmlcachegen.
qt_add_executable(app_executable WIN32 MACOSX_BUNDLE main.cpp)
# RigTune.app and RigTune.exe; rigtune on Linux, as executables there are
# named (D77)
if(APPLE OR WIN32)
    set_target_properties(app_executable PROPERTIES OUTPUT_NAME "${APP_NAME}")
else()
    set_target_properties(app_executable PROPERTIES OUTPUT_NAME "${APP_ID}")
endif()
target_link_libraries(app_executable PRIVATE
    app_services app_viewmodels app_viewmodelsplugin app_ui app_uiplugin app_style app_styleplugin
    app_charts app_chartsplugin
    app_benchmark Qt6::Quick Qt6::QuickControls2 Qt6::Svg)
app_warnings(app_executable)
