// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import App.Ui

// A peak meter bar with its value (DESIGN.md §5.8, §6.2): −60 to 0 dBFS,
// and a latched CLIP label in white on #c62828 with an icon and the word.
Item {
    id: meter

    property real fraction: 0     // 0-1 over the bar's range
    property bool clipped: false
    property string valueText
    property string label
    property int labelWidth: -1   // a fixed width, eliding; -1: the label's own
    property int barWidth: 56
    property int valueWidth: 34   // "−60"; "−60 dBFS" needs about 70
    signal clicked

    implicitWidth: row.implicitWidth
    implicitHeight: 20

    Accessible.role: Accessible.ProgressBar
    Accessible.focusable: true

    Row {
        id: row
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6

        Label {
            visible: meter.label !== ""
            text: meter.label
            color: Theme.textSecondary
            width: meter.labelWidth >= 0 ? meter.labelWidth : implicitWidth
            elide: Text.ElideRight
            anchors.verticalCenter: parent.verticalCenter
        }
        Rectangle {
            width: meter.barWidth
            height: 8
            radius: 2
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.grid
            Rectangle {
                width: parent.width * Math.max(0, Math.min(1, meter.fraction))
                height: parent.height
                radius: 2
                color: meter.clipped ? "#c62828" : meter.fraction > 0.95 ? Theme.warning : Theme.good
            }
        }
        Rectangle {
            visible: meter.clipped
            anchors.verticalCenter: parent.verticalCenter
            width: clipRow.implicitWidth + 8
            height: 18
            radius: 3
            color: "#c62828"
            Row {
                id: clipRow
                anchors.centerIn: parent
                spacing: 3
                Icon {
                    iconName: "triangle-alert"
                    size: 12
                    color: "white"
                    anchors.verticalCenter: parent.verticalCenter
                }
                Label {
                    text: qsTr("CLIP")
                    color: "white"
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                }
            }
        }
        Label {
            visible: !meter.clipped
            text: meter.valueText
            color: Theme.textPrimary
            font.features: { "tnum": 1 }
            width: meter.valueWidth
            horizontalAlignment: Text.AlignRight
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: meter.clicked()
    }
}
