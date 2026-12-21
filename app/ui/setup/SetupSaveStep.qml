// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// Step ⑤: save these settings as an I/O preset (DESIGN.md §6.5). Finish,
// at the bottom of the sheet, saves it and starts measuring.
FocusScope {
    id: step

    required property SetupViewModel setup
    required property AppViewModel app

    ColumnLayout {
        anchors.fill: parent
        spacing: 16

        Label {
            text: qsTr("Save these settings so you can use them again.")
            font.pixelSize: Theme.bodySize + 6
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 12
            Layout.fillWidth: true

            Label {
                text: qsTr("Preset name")
            }
            TextField {
                id: name
                objectName: "setupPresetName"
                focus: true
                text: step.setup.presetName
                selectByMouse: true
                Layout.fillWidth: true
                Accessible.name: qsTr("Preset name")
                onTextEdited: step.setup.presetName = text
                onAccepted: step.setup.next()
            }
            Label {
                text: qsTr("Includes")
                Layout.alignment: Qt.AlignTop
            }
            Label {
                text: step.setup.mode === SetupViewModel.TuneSystem
                      ? qsTr("Interface, sample rate, mic and reference inputs, test-signal outputs, mic calibration file, delay")
                      : qsTr("Interface, sample rate, mic input, mic calibration file")
                color: Theme.textSecondary
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }
        CheckBox {
            text: qsTr("Use this preset when %1 starts").arg(step.app.appName)
            checked: step.setup.useAtStart
            onToggled: step.setup.useAtStart = checked
        }
        Item {
            Layout.fillHeight: true
        }
    }
}
