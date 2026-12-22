// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The Setup assistant (DESIGN.md §6): a modal 720 × 560 sheet with the step
// bar on top, the step's content, and Back / Skip / Next at the bottom.
// Esc or ✕ asks "Leave setup?"; what was done so far is kept. While the
// test signal plays, the large STOP SIGNAL button is always shown, and G
// works here too.
Item {
    id: host

    required property AppViewModel app
    readonly property SetupViewModel setup: app.setup
    readonly property GeneratorViewModel generator: setup.generator

    AppPopup {
        id: sheet
        accessibleName: qsTr("Setup")
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(720, parent.width - 24)
        height: Math.min(560, parent.height - 24)
        modal: true
        focus: true
        visible: true
        padding: 0
        closePolicy: Popup.NoAutoClose

        background: Rectangle {
            color: Theme.panel
            border.color: Theme.grid
            radius: 8
        }

        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, 0.5)
        }

        // the step takes the focus once the sheet is open: before that,
        // forceActiveFocus() in the step's Loader has no window to act in
        onOpened: stepLoader.item.forceActiveFocus()

        contentItem: ColumnLayout {
            spacing: 0
            // on the content: Accessible attaches to items, and a Popup is not one
            Accessible.role: Accessible.Dialog
            Accessible.name: qsTr("Setup")

            Keys.onEscapePressed: leave.open()

            // ① Interface ── ② Channels ── ③ Level ── ④ Delay ── ⑤ Save   [✕]
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 52
                Layout.leftMargin: 16
                Layout.rightMargin: 8
                spacing: 4

                Label {
                    visible: host.setup.step === 0
                    text: qsTr("Setup")
                    font.pixelSize: Theme.bodySize + 2
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                }
                Row {
                    visible: host.setup.step > 0
                    spacing: 2
                    Layout.fillWidth: true
                    Repeater {
                        model: host.setup.stepNames
                        Row {
                            id: stepItem
                            required property int index
                            required property string modelData
                            readonly property int number: host.setup.stepNumbers[index]
                            readonly property bool current: host.setup.step === number
                            readonly property bool reachable: number <= host.setup.visitedStep && !current
                            spacing: 2
                            Rectangle {
                                visible: stepItem.index > 0
                                width: 18
                                height: 1
                                color: Theme.grid
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            AbstractButton {
                                id: stepButton
                                enabled: stepItem.reachable
                                focusPolicy: Qt.TabFocus
                                implicitWidth: stepLabel.implicitWidth + 12
                                implicitHeight: 30
                                onClicked: host.setup.goToStep(stepItem.number)
                                Accessible.role: Accessible.PageTab
                                Accessible.name: qsTr("Step %1, %2").arg(stepItem.index + 1).arg(stepItem.modelData)
                                Accessible.selected: stepItem.current
                                background: Rectangle {
                                    radius: 4
                                    color: stepItem.current ? Qt.alpha(Theme.accent, 0.18)
                                         : stepButton.hovered ? Qt.alpha(Theme.textPrimary, 0.06) : "transparent"
                                    border.width: stepButton.visualFocus ? 1 : 0
                                    border.color: Theme.accent
                                }
                                contentItem: Label {
                                    id: stepLabel
                                    // ① ② ③ …
                                    text: String.fromCharCode(0x2460 + stepItem.index) + " " + stepItem.modelData
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    color: stepItem.current ? Theme.textPrimary
                                         : stepItem.number <= host.setup.visitedStep ? Theme.textPrimary : Theme.textSecondary
                                    font.weight: stepItem.current ? Font.DemiBold : Font.Normal
                                }
                            }
                        }
                    }
                }
                // the STOP SIGNAL button whenever the signal plays (§6)
                Button {
                    objectName: "setupStopSignal"
                    visible: host.generator.playing
                    text: qsTr("STOP SIGNAL")
                    icon.source: "qrc:/icons/square.svg"
                    icon.width: 16
                    icon.height: 16
                    icon.color: "#1a1a1a"
                    font.weight: Font.Bold
                    Layout.preferredWidth: 132
                    Layout.preferredHeight: 36
                    palette.button: Theme.warning
                    palette.buttonText: "#1a1a1a"
                    onClicked: host.generator.stop()
                    Accessible.description: qsTr("Stop the test signal (G)")
                }
                IconButton {
                    objectName: "setupClose"
                    iconName: "x"
                    tip: qsTr("Leave setup (Esc)")
                    onClicked: leave.open()
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: Theme.grid
            }

            // the step
            Loader {
                id: stepLoader
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 20
                focus: true
                sourceComponent: [modeStep, interfaceStep, channelsStep, levelStep, delayStep, saveStep][host.setup.step]
                onLoaded: if (sheet.opened) item.forceActiveFocus()
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: Theme.grid
            }
            // [Back]                       [Skip this step]   [Next ▸]
            RowLayout {
                visible: host.setup.step > 0
                Layout.fillWidth: true
                Layout.margins: 12
                spacing: 8
                Button {
                    objectName: "setupBack"
                    text: qsTr("Back")
                    enabled: host.setup.canGoBack
                    onClicked: host.setup.back()
                }
                Item {
                    Layout.fillWidth: true
                }
                Button {
                    objectName: "setupSkip"
                    visible: host.setup.canSkip
                    text: qsTr("Skip this step")
                    flat: true
                    onClicked: host.setup.skip()
                }
                Button {
                    id: nextButton
                    objectName: "setupNext"
                    text: host.setup.nextText
                    highlighted: true
                    enabled: host.setup.canGoNext
                    icon.source: host.setup.nextText === qsTr("Next") ? "qrc:/icons/chevron-right.svg" : "qrc:/icons/check.svg"
                    icon.width: 16
                    icon.height: 16
                    LayoutMirroring.enabled: true
                    onClicked: host.setup.next()
                }
            }
        }

        Shortcut {
            sequence: "G"
            enabled: sheet.opened && !host.app.commands.isTextInput(sheet.contentItem.Window.activeFocusItem)
            onActivated: host.generator.toggle()
        }
    }

    // "Leave setup? Your choices so far are kept." [Leave] [Stay]
    AppDialog {
        id: leave
        width: 380
        title: qsTr("Leave setup?")
        Label {
            text: qsTr("Your choices so far are kept.")
            wrapMode: Text.Wrap
            width: parent.width
        }
        footer: DialogButtonBox {
            Button {
                text: qsTr("Leave")
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            Button {
                text: qsTr("Stay")
                highlighted: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
        onAccepted: host.setup.close()
    }

    Component {
        id: modeStep
        SetupModeStep {
            setup: host.setup
        }
    }
    Component {
        id: interfaceStep
        SetupInterfaceStep {
            setup: host.setup
        }
    }
    Component {
        id: channelsStep
        SetupChannelsStep {
            setup: host.setup
        }
    }
    Component {
        id: levelStep
        SetupLevelStep {
            setup: host.setup
            app: host.app
        }
    }
    Component {
        id: delayStep
        SetupDelayStep {
            setup: host.setup
        }
    }
    Component {
        id: saveStep
        SetupSaveStep {
            setup: host.setup
            app: host.app
        }
    }
}
