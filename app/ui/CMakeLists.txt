# SPDX-License-Identifier: GPL-3.0-or-later
#
# The QML of the interface (CLAUDE.md rule 5), as the module App.Ui: the
# Theme tokens and the plot views built on App.Charts. Executables link
# app_uiplugin and import it with Q_IMPORT_QML_PLUGIN(App_UiPlugin).

set_source_files_properties(Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_library(app_ui STATIC)
qt_add_qml_module(app_ui
    URI App.Ui
    VERSION 1.0
    QML_FILES
        Theme.qml
        charts/Crosshair.qml
        charts/FrequencyPlotView.qml
        charts/PlotFrame.qml
        charts/PlotPointer.qml
        charts/SpectrogramView.qml
        charts/TimePlotView.qml
    IMPORTS
        App.Charts
)
target_link_libraries(app_ui PRIVATE app_charts app_chartsplugin)

if(APP_BUILD_TOOLS)
    add_subdirectory(gallery)
endif()
