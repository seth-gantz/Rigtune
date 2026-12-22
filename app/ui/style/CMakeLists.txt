# SPDX-License-Identifier: GPL-3.0-or-later
#
# App.Style (DESIGN.md D60, D71): the Qt Quick Controls style of the app.
# It is Fusion, with 3:1 outlines on text fields, spin boxes, and check and
# radio boxes; every other control falls back to Fusion's. Executables
# select it with QQuickStyle::setStyle("App.Style"), link app_styleplugin
# and import it with Q_IMPORT_QML_PLUGIN(App_StylePlugin).

qt_add_library(app_style STATIC)
qt_add_qml_module(app_style
    URI App.Style
    VERSION 1.0
    QML_FILES
        CheckBox.qml
        RadioButton.qml
        SpinBox.qml
        TextArea.qml
        TextField.qml
    IMPORTS
        QtQuick.Controls.Fusion
    DEPENDENCIES
        App.Ui
)
target_link_libraries(app_style PRIVATE app_ui app_uiplugin Qt6::QuickControls2)
