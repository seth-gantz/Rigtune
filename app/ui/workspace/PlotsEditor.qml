// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// [⋯ Plots] (DESIGN.md §5.2): the plot types with checkboxes and up/down
// buttons. Any change makes the layout Custom (D4); at most 4 plots.
AppPopup {
    id: editor
    accessibleName: qsTr("Plots")

    required property LayoutViewModel layout

    // the list being edited: the shown plots first, in order, then the rest
    property var order: []
    property var checkedTypes: []

    width: 300
    padding: 14
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    onAboutToShow: {
        const shown = layout.plots.map(p => p.type)
        const rest = []
        for (let t = 0; t < layout.plotTypeNames.length; ++t) {
            if (shown.indexOf(t) < 0)
                rest.push(t)
        }
        order = shown.concat(rest)
        checkedTypes = shown
    }

    function apply() {
        layout.customPlots = order.filter(t => checkedTypes.indexOf(t) >= 0)
    }
    function move(position, step) {
        const list = order.slice()
        const target = position + step
        if (target < 0 || target >= list.length)
            return
        const t = list[position]
        list[position] = list[target]
        list[target] = t
        order = list
        apply()
    }

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.grid
        radius: 6
    }

    contentItem: ColumnLayout {
        spacing: 2
        Heading {
            text: qsTr("Plots")
        }
        Label {
            text: qsTr("Up to 4, top to bottom. Changing them makes the layout Custom.")
            color: Theme.textSecondary
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Layout.bottomMargin: 6
        }
        Repeater {
            model: editor.order
            RowLayout {
                required property int modelData
                required property int index
                readonly property bool on: editor.checkedTypes.indexOf(modelData) >= 0
                Layout.fillWidth: true
                CheckBox {
                    text: editor.layout.plotTypeNames[parent.modelData]
                    checked: parent.on
                    enabled: parent.on || editor.checkedTypes.length < 4
                    Layout.fillWidth: true
                    onToggled: {
                        const type = parent.modelData
                        const list = editor.checkedTypes.filter(t => t !== type)
                        if (checked)
                            list.push(type)
                        if (list.length === 0) {
                            checked = true
                            return
                        }
                        editor.checkedTypes = list
                        editor.apply()
                    }
                }
                IconButton {
                    iconName: "chevron-down"
                    rotation: 180
                    tip: qsTr("Move up")
                    implicitWidth: 28
                    implicitHeight: 28
                    enabled: parent.index > 0
                    onClicked: editor.move(parent.index, -1)
                }
                IconButton {
                    iconName: "chevron-down"
                    tip: qsTr("Move down")
                    implicitWidth: 28
                    implicitHeight: 28
                    enabled: parent.index < editor.order.length - 1
                    onClicked: editor.move(parent.index, 1)
                }
            }
        }
    }
}
