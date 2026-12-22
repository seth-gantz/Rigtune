// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// One tile of the SPL panel (DESIGN.md §7): the meter's name, its number
// in tabular figures, its unit, and "Over limit" with an icon and an amber
// border when the value is above the tile's limit. A click opens the
// popover that changes what the tile shows.
AbstractButton {
    id: tile

    required property SplViewModel spl
    required property int index
    required property string title
    required property string valueText
    required property string unit
    required property bool overLimit
    required property int quantity
    required property int curve
    required property int time
    required property int leqMinutes
    required property bool hold
    required property bool holdAllowed
    required property bool curveAllowed
    required property bool timeAllowed
    required property bool limitOn
    required property real limit
    required property string accessibleText

    objectName: "splTile" + index
    focusPolicy: Qt.TabFocus
    onClicked: popover.open()

    Accessible.role: Accessible.Button
    Accessible.name: accessibleText
    Accessible.description: qsTr("Change what this tile shows")

    background: Rectangle {
        color: tile.hovered ? Qt.alpha(Theme.textPrimary, 0.05) : "transparent"
        radius: 6
        border.width: tile.overLimit ? 2 : 1
        border.color: tile.overLimit ? Theme.warning : tile.visualFocus ? Theme.accent : Theme.grid
    }

    contentItem: Item {
        Label {
            id: name
            x: 10
            y: 6
            width: parent.width - 20
            text: tile.title
            color: Theme.textSecondary
            font.pixelSize: 15
            // "LCpeak Fast (max)" in a narrow tile: smaller, then cut
            fontSizeMode: Text.HorizontalFit
            minimumPixelSize: 11
            elide: Text.ElideRight
        }
        Row {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: (name.height + 6 - (warning.visible ? warning.height : 0)) / 2
            spacing: 6
            Text {
                id: number
                objectName: "splValue"
                text: tile.valueText
                color: Theme.textPrimary
                // 72 px at full size (§7), smaller in a short panel
                font.pixelSize: Math.max(24, Math.min(72, tile.height - 56))
                font.features: { "tnum": 1 }
                font.weight: Font.Light
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 18
                width: Math.min(implicitWidth, tile.width - 20 - unitLabel.implicitWidth - 6)
            }
            Label {
                id: unitLabel
                text: tile.unit
                color: Theme.textSecondary
                font.pixelSize: 15
                anchors.baseline: number.baseline
            }
        }
        RowLayout {
            id: warning
            visible: tile.overLimit
            x: 10
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 6
            spacing: 4
            Icon {
                iconName: "triangle-alert"
                size: 14
                color: Theme.warningText
            }
            Label {
                text: qsTr("Over limit")
                color: Theme.warningText
                font.pixelSize: Theme.headingSize
            }
        }
    }

    AppPopup {
        id: popover
        accessibleName: qsTr("SPL tile settings")
        y: tile.height + 4
        // kept inside the window: moved up over the tile near the bottom
        margins: 8
        padding: 12
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            color: Theme.panel
            border.color: Theme.grid
            radius: 6
        }

        function apply(quantity, curve, time, minutes, hold) {
            tile.spl.setTile(tile.index, quantity, curve, time, minutes, hold)
        }

        contentItem: GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 8

            FormLabel {
                text: qsTr("Shows")
            }
            ComboBox {
                objectName: "splQuantity"
                // the column's width: "Fast (125 ms average)" in full (§7)
                Layout.preferredWidth: 220
                model: tile.spl.quantityNames
                currentIndex: tile.quantity
                onActivated: (index) => popover.apply(index, tile.curve, tile.time, tile.leqMinutes, tile.hold)
                Layout.fillWidth: true
                Accessible.name: qsTr("Shows")
            }
            FormLabel {
                visible: tile.curveAllowed
                text: qsTr("Weighting")
            }
            ComboBox {
                visible: tile.curveAllowed
                model: tile.spl.curveNames
                currentIndex: tile.curve
                onActivated: (index) => popover.apply(tile.quantity, index, tile.time, tile.leqMinutes, tile.hold)
                Layout.fillWidth: true
                Accessible.name: qsTr("Weighting")
            }
            FormLabel {
                visible: tile.timeAllowed
                text: qsTr("Time")
            }
            ComboBox {
                visible: tile.timeAllowed
                model: tile.spl.timeNames
                currentIndex: tile.time
                onActivated: (index) => popover.apply(tile.quantity, tile.curve, index, tile.leqMinutes, tile.hold)
                Layout.fillWidth: true
                Accessible.name: qsTr("Time")
            }
            FormLabel {
                visible: tile.quantity === SplViewModel.Leq
                text: qsTr("Over")
            }
            ComboBox {
                visible: tile.quantity === SplViewModel.Leq
                model: tile.spl.leqMinutes.map(m => qsTr("%1 min").arg(m))
                currentIndex: tile.spl.leqMinutes.indexOf(tile.leqMinutes)
                onActivated: (index) => popover.apply(tile.quantity, tile.curve, tile.time, tile.spl.leqMinutes[index], tile.hold)
                Layout.fillWidth: true
                Accessible.name: qsTr("Leq over")
            }
            CheckBox {
                visible: tile.holdAllowed
                text: qsTr("Maximum since reset")
                checked: tile.hold
                onToggled: popover.apply(tile.quantity, tile.curve, tile.time, tile.leqMinutes, checked)
                Layout.columnSpan: 2
            }
            CheckBox {
                id: limitBox
                visible: tile.quantity !== SplViewModel.Clock
                text: qsTr("Limit")
                checked: tile.limitOn
                onToggled: tile.spl.setLimit(tile.index, checked, tile.limit)
            }
            SpinBox {
                visible: limitBox.visible
                enabled: tile.limitOn
                from: -2000
                to: 2000
                editable: true
                value: Math.round(tile.limit * 10)
                onValueModified: tile.spl.setLimit(tile.index, tile.limitOn, value / 10)
                textFromValue: (tenths) => (tenths < 0 ? "\u2212" : "") + (Math.abs(tenths) / 10).toFixed(1) + " " + tile.unit
                valueFromText: (text) => Math.round(parseFloat(text.replace("\u2212", "-").replace(",", ".")) * 10)
                validator: RegularExpressionValidator {
                    regularExpression: /[-−]?\d{0,3}([.,]\d)?.*/
                }
                Layout.fillWidth: true
                Accessible.name: qsTr("Limit")
            }
        }
    }
}
