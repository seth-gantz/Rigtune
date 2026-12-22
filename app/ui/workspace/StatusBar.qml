// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The status bar (DESIGN.md §5.8), 28 px: input meters, sample rate and
// buffer size, CPU, the selected measurement's delay, and the test signal,
// which toggles when clicked.
ToolBar {
    id: bar

    required property AppViewModel app
    readonly property StatusViewModel status: app.status
    readonly property MeterListModel meters: status.meters
    // more than 4 inputs collapse into "In 1–8 ▾"
    readonly property bool collapsed: meters.count > 4

    function focusFirst() {
        signalButton.forceActiveFocus(Qt.TabFocusReason)
    }

    implicitHeight: 28
    padding: 0
    leftPadding: 8
    rightPadding: 8
    position: ToolBar.Footer
    font.pixelSize: Theme.headingSize + 1

    background: Rectangle {
        color: Theme.panel
        Rectangle {
            width: parent.width
            height: 1
            color: Theme.grid
        }
    }
    Accessible.role: Accessible.StatusBar
    Accessible.name: qsTr("Status")

    component Separator: Rectangle {
        width: 1
        Layout.preferredHeight: 16
        Layout.alignment: Qt.AlignVCenter
        color: Theme.grid
    }

    RowLayout {
        anchors.fill: parent
        spacing: 10

        Label {
            visible: bar.meters.count === 0
            text: qsTr("No inputs in use")
            color: Theme.textSecondary
        }
        Repeater {
            model: bar.collapsed ? null : bar.meters
            LevelMeter {
                required property var model
                label: model.label
                valueText: model.levelText
                fraction: model.fraction
                clipped: model.clipped
                barWidth: 44
                Accessible.name: model.accessibleText
                onClicked: {
                    if (clipped)
                        bar.status.resetClip()
                    bar.status.selectChannel(model.channel)
                }
                ToolTip.visible: hoverArea.hovered
                ToolTip.delay: 700
                ToolTip.text: clipped ? qsTr("Clipping. Click to clear, or press R.")
                                      : qsTr("Click to select the measurement that uses this input.")
                HoverHandler {
                    id: hoverArea
                }
            }
        }
        Button {
            visible: bar.collapsed
            flat: true
            text: (bar.status.meters.anyClipped ? "\u26a0 " : "")
                  + qsTr("In %1\u2013%2").arg(bar.meters.count > 0 ? bar.meters.channelAt(0) + 1 : 0)
                                         .arg(bar.meters.count > 0 ? bar.meters.channelAt(bar.meters.count - 1) + 1 : 0)
            icon.source: "qrc:/icons/chevron-down.svg"
            icon.width: 14
            icon.height: 14
            LayoutMirroring.enabled: true
            Layout.preferredHeight: 24
            onClicked: allMeters.open()
            AppPopup {
                id: allMeters
                accessibleName: qsTr("Input meters")
                y: -height - 6
                padding: 12
                background: Rectangle {
                    color: Theme.panel
                    border.color: Theme.grid
                    radius: 6
                }
                contentItem: GridLayout {
                    columns: 2
                    columnSpacing: 16
                    rowSpacing: 6
                    Repeater {
                        model: bar.collapsed ? bar.meters : null
                        LevelMeter {
                            required property var model
                            label: model.label
                            valueText: model.levelText
                            fraction: model.fraction
                            clipped: model.clipped
                            barWidth: 80
                            Accessible.name: model.accessibleText
                            onClicked: {
                                if (clipped)
                                    bar.status.resetClip()
                                bar.status.selectChannel(model.channel)
                            }
                        }
                    }
                }
            }
        }

        Separator {}
        Label {
            text: bar.status.formatText
            color: Theme.textSecondary
            visible: text !== ""
        }
        Separator {
            visible: bar.status.formatText !== ""
        }
        Label {
            text: bar.status.cpuText
            color: Theme.textSecondary
            font.features: { "tnum": 1 }
            ToolTip.visible: cpuHover.hovered
            ToolTip.delay: 700
            ToolTip.text: qsTr("This app's share of the whole processor, all cores together.")
            HoverHandler {
                id: cpuHover
            }
        }
        Separator {
            visible: bar.status.delayText !== ""
        }
        Label {
            visible: text !== ""
            text: bar.status.delayText
            color: Theme.textSecondary
            font.features: { "tnum": 1 }
        }

        Item {
            Layout.fillWidth: true
        }

        // ● Pink noise −18 dBFS in amber while playing; click toggles
        AbstractButton {
            id: signalButton
            focusPolicy: Qt.TabFocus
            implicitWidth: signalRow.implicitWidth + 12
            implicitHeight: 22
            onClicked: bar.app.generator.toggle()
            Accessible.role: Accessible.Button
            Accessible.name: bar.status.signalAccessibleText
            Accessible.description: bar.status.signalPlaying ? qsTr("Click to stop the test signal") : qsTr("Click to play the test signal")
            background: Rectangle {
                radius: 3
                color: bar.status.signalPlaying ? Qt.alpha(Theme.warning, 0.18) : "transparent"
                border.width: signalButton.visualFocus ? 1 : 0
                border.color: Theme.accent
            }
            contentItem: Row {
                id: signalRow
                spacing: 6
                leftPadding: 6
                // the text starts with its own ● while playing
                Label {
                    text: bar.status.signalText
                    color: bar.status.signalPlaying ? Theme.warningText : Theme.textSecondary
                    font.weight: bar.status.signalPlaying ? Font.DemiBold : Font.Normal
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: Accessible.description + " (G)"
        }
    }
}
