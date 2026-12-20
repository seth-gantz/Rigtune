# SPDX-License-Identifier: GPL-3.0-or-later
#
# The QML of tools/chart-gallery (PLAN.md §2.2), as the module App.Gallery.
# Not part of the app.

qt_add_library(app_gallery STATIC)
qt_add_qml_module(app_gallery
    URI App.Gallery
    VERSION 1.0
    QML_FILES
        Gallery.qml
        TransferFunctionStack.qml
    IMPORTS
        App.Charts
        App.Ui
)
target_link_libraries(app_gallery PRIVATE app_charts app_chartsplugin app_ui app_uiplugin)
