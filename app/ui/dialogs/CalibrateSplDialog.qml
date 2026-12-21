// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// Calibrate SPL (DESIGN.md §16.2): the calibrator's level, the current
// reading, and Calibrate once the reading has been steady within ±0.5 dB
// for 2 s. Calibrating sets the measurement's gain, as OSM's "94 dB"
// button did, as one undoable step.
AppDialog {
    id: dialog

    required property AppViewModel app
    readonly property SplViewModel spl: app.spl

    objectName: "calibrateSplDialog"
    width: 520
    title: spl.calibrationTitle

    onOpened: spl.startCalibration()
    onClosed: spl.stopCalibration()

    ColumnLayout {
        width: parent.width
        spacing: 14

        Label {
            text: qsTr("1. Put your calibrator on the mic and switch it on.")
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        RowLayout {
            spacing: 10
            Label {
                text: qsTr("2. Choose its level:")
            }
            ButtonGroup {
                id: levels
            }
            RadioButton {
                objectName: "calibrator94"
                text: qsTr("94 dB")
                ButtonGroup.group: levels
                checked: dialog.spl.calibratorLevel === 94
                onToggled: if (checked) dialog.spl.calibratorLevel = 94
            }
            RadioButton {
                text: qsTr("114 dB")
                ButtonGroup.group: levels
                checked: dialog.spl.calibratorLevel === 114
                onToggled: if (checked) dialog.spl.calibratorLevel = 114
            }
            RadioButton {
                id: other
                text: qsTr("Other")
                ButtonGroup.group: levels
                checked: dialog.spl.calibratorLevel !== 94 && dialog.spl.calibratorLevel !== 114
                onToggled: if (checked) dialog.spl.calibratorLevel = otherLevel.value / 10
            }
            SpinBox {
                id: otherLevel
                enabled: other.checked
                from: 400
                to: 1500
                value: 1000
                editable: true
                textFromValue: (tenths) => (tenths / 10).toFixed(1) + " dB"
                valueFromText: (text) => Math.round(parseFloat(text.replace(",", ".")) * 10)
                onValueModified: dialog.spl.calibratorLevel = value / 10
                Accessible.name: qsTr("Calibrator level")
            }
        }

        RowLayout {
            spacing: 10
            Label {
                text: qsTr("3. Current reading:")
            }
            Label {
                objectName: "calibrationReading"
                text: dialog.spl.readingText
                font.features: { "tnum": 1 }
                Layout.minimumWidth: 90
            }
            ProgressBar {
                from: 0
                to: 1
                value: dialog.spl.readingFraction
                Layout.preferredWidth: 120
                Accessible.name: qsTr("Mic level")
            }
            RowLayout {
                spacing: 4
                Icon {
                    iconName: dialog.spl.steady ? "circle-check" : "circle"
                    size: 14
                    color: dialog.spl.steady ? Theme.good : Theme.textSecondary
                }
                Label {
                    objectName: "calibrationSteady"
                    text: dialog.spl.steady ? qsTr("steady") : qsTr("waiting for a steady level")
                    color: dialog.spl.steady ? Theme.good : Theme.textSecondary
                }
            }
        }

        Label {
            visible: dialog.spl.afterText !== ""
            text: qsTr("After calibrating: %1").arg(dialog.spl.afterText)
            color: Theme.textSecondary
        }
    }

    footer: DialogButtonBox {
        Button {
            text: qsTr("Cancel")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
        Button {
            objectName: "calibrateButton"
            text: qsTr("Calibrate")
            enabled: dialog.spl.steady
            highlighted: true
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }
    onAccepted: spl.calibrate()
}
