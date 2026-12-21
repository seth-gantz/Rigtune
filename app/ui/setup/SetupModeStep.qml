// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// Step 0, the first launch only (DESIGN.md §6): what the user wants to do.
// The choice can be changed later in step ①.
FocusScope {
    id: step

    required property SetupViewModel setup

    component Choice: AbstractButton {
        id: choice
        property string title
        property string description
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.maximumHeight: 200
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.Button
        Accessible.name: title
        Accessible.description: description
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        background: Rectangle {
            radius: 8
            color: choice.hovered ? Qt.alpha(Theme.accent, 0.10) : Theme.window
            border.width: choice.visualFocus || choice.hovered ? 2 : 1
            border.color: choice.visualFocus || choice.hovered ? Theme.accent : Theme.grid
        }
        contentItem: ColumnLayout {
            spacing: 8
            Label {
                text: choice.title
                font.pixelSize: Theme.bodySize + 2
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Label {
                text: choice.description
                color: Theme.textSecondary
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Item {
                Layout.fillHeight: true
            }
        }
        padding: 20
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 20

        Label {
            text: qsTr("What do you want to do?")
            font.pixelSize: Theme.bodySize + 6
            font.weight: Font.DemiBold
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16
            Choice {
                id: tune
                objectName: "setupTune"
                focus: true
                title: qsTr("Tune a sound system")
                description: qsTr("Compare the mic with the signal sent to the speakers (transfer function). Needs an output and a loopback cable, or uses the internal reference.")
                onClicked: {
                    step.setup.mode = SetupViewModel.TuneSystem
                    step.setup.next()
                }
                KeyNavigation.right: measureOnly
            }
            Choice {
                id: measureOnly
                objectName: "setupMeasureOnly"
                title: qsTr("Measure level and spectrum only")
                description: qsTr("Just a mic: RTA and SPL meters. No test signal needed.")
                onClicked: {
                    step.setup.mode = SetupViewModel.MeasureOnly
                    step.setup.next()
                }
                KeyNavigation.left: tune
            }
        }
        Item {
            Layout.fillHeight: true
        }
    }
}
