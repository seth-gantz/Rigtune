# SPDX-License-Identifier: GPL-3.0-or-later
#
# The chart items (docs/ARCHITECTURE.md §5), as the QML module App.Charts.
# A static library: executables link app_chartsplugin and import it with
# Q_IMPORT_QML_PLUGIN(App_ChartsPlugin). Tests that build items from C++
# link app_charts alone.

qt_add_library(app_charts STATIC)
qt_add_qml_module(app_charts
    URI App.Charts
    VERSION 1.0
    SOURCES
        chartgeometry.cpp chartgeometry.h
        chartstats.cpp chartstats.h
        crosshairreadout.cpp crosshairreadout.h
        charttrace.cpp charttrace.h
        frequencyaxis.cpp frequencyaxis.h
        frequencyplotitem.cpp frequencyplotitem.h
        griditem.cpp griditem.h
        inferno.h
        plotitem.cpp plotitem.h
        spectrogramitem.cpp spectrogramitem.h
        timeplotitem.cpp timeplotitem.h
        valueaxis.cpp valueaxis.h
        valuestablemodel.cpp valuestablemodel.h
)
target_include_directories(app_charts PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(app_charts PUBLIC engine Qt6::Quick PRIVATE Qt6::GuiPrivate)
app_warnings(app_charts)
app_warnings(app_chartsplugin)
