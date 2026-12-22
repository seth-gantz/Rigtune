// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The colour popover (DESIGN.md §9.3): the 8 slot colours, named by hue for
// screen readers ("Slot 2, orange"), and Custom colour… through the
// platform colour dialog.
AppPopup {
    id: popover

    required property TracesViewModel traces
    required property int traceRow
    property int slot: -1

    padding: 10
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    accessibleName: qsTr("Colour")

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.grid
        radius: 6
    }

    contentItem: ColumnLayout {
        spacing: 8
        Grid {
            columns: 4
            spacing: 6
            Repeater {
                model: Theme.traceColors.length
                AbstractButton {
                    id: swatchButton
                    required property int index
                    width: 28
                    height: 28
                    focusPolicy: Qt.StrongFocus
                    onClicked: {
                        popover.traces.setSlot(popover.traceRow, index)
                        popover.close()
                    }
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: qsTr("Slot %1, %2").arg(index + 1).arg(Theme.traceColorNames[index])
                    Accessible.checked: popover.slot === index
                    background: Rectangle {
                        radius: 14
                        color: Theme.traceColors[swatchButton.index]
                        border.width: popover.slot === swatchButton.index || swatchButton.visualFocus ? 2 : 0
                        border.color: Theme.textPrimary
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: 700
                    ToolTip.text: Accessible.name
                }
            }
        }
        Button {
            text: qsTr("Custom colour…")
            flat: true
            Layout.fillWidth: true
            onClicked: {
                popover.close()
                colourDialog.open()
            }
        }
    }

    ColorDialog {
        id: colourDialog
        title: qsTr("Trace colour")
        onAccepted: popover.traces.setCustomColor(popover.traceRow, selectedColor)
    }
}
