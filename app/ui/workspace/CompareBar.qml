// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The compare bar (DESIGN.md §8), above the plots while Compare is on:
//   A (after) [▾]  B (before) [▾]  [⇄ Swap]   Show: [Both | Before | After]
//   [✓] Show difference A − B                              [⋯] [Done  Esc]
// With fewer than two traces chosen it says what it needs.
Rectangle {
    id: bar

    required property AppViewModel app
    readonly property CompareViewModel compare: app.compare
    property bool modalOpen: false

    visible: compare.active
    implicitHeight: visible ? column.implicitHeight + 16 : 0
    color: Theme.panel
    border.color: Theme.grid

    Accessible.role: Accessible.ToolBar
    Accessible.name: qsTr("Compare")

    // §8: the difference wears the text colour, so it is never taken for
    // a measurement.
    Binding {
        target: bar.compare
        property: "differenceColor"
        value: Theme.textPrimary
    }

    Shortcut {
        sequence: "Esc"
        enabled: bar.compare.active && !bar.modalOpen
        onActivated: bar.compare.done()
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        Flow {
            Layout.fillWidth: true
            spacing: 8

            Label {
                text: qsTr("Compare")
                font.weight: Font.DemiBold
                height: aBox.height
                verticalAlignment: Text.AlignVCenter
            }
            Label {
                text: qsTr("A (after)")
                color: Theme.textSecondary
                height: aBox.height
                verticalAlignment: Text.AlignVCenter
            }
            ComboBox {
                id: aBox
                objectName: "compareA"
                width: 190
                model: bar.compare.candidates
                currentIndex: bar.compare.a
                displayText: currentIndex < 0 ? qsTr("Choose a trace") : currentText
                onActivated: (index) => bar.compare.a = index
                Accessible.name: qsTr("A, the trace after the change")
            }
            Label {
                text: qsTr("B (before)")
                color: Theme.textSecondary
                height: bBox.height
                verticalAlignment: Text.AlignVCenter
            }
            ComboBox {
                id: bBox
                objectName: "compareB"
                width: 190
                model: bar.compare.candidates
                currentIndex: bar.compare.b
                displayText: currentIndex < 0 ? qsTr("Choose a trace") : currentText
                onActivated: (index) => bar.compare.b = index
                Accessible.name: qsTr("B, the trace before the change")
            }
            IconButton {
                iconName: "arrow-left-right"
                text: qsTr("Swap")
                tip: qsTr("Exchange A and B")
                enabled: bar.compare.ready
                onClicked: bar.compare.swap()
            }
            Label {
                text: qsTr("Show")
                color: Theme.textSecondary
                height: aBox.height
                verticalAlignment: Text.AlignVCenter
            }
            // Both | Before | After, a segmented control; B cycles it
            Row {
                id: segments
                spacing: 0
                Accessible.role: Accessible.PageTabList
                Accessible.name: qsTr("Show, B cycles it")
                Repeater {
                    model: bar.compare.showNames
                    Button {
                        required property int index
                        required property string modelData
                        text: modelData
                        checkable: true
                        checked: bar.compare.show === index
                        // Fusion barely changes a checked button; the
                        // accent fill shows which view is on.
                        highlighted: checked
                        enabled: bar.compare.ready
                        focusPolicy: Qt.TabFocus
                        onClicked: bar.compare.show = index
                        Accessible.role: Accessible.PageTab
                        ToolTip.visible: hovered
                        ToolTip.delay: 700
                        ToolTip.text: index === 0 ? qsTr("A and B (B)")
                                    : index === 1 ? qsTr("Only B, the trace before (B)")
                                                  : qsTr("Only A, the trace after (B)")
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            CheckBox {
                text: qsTr("Show difference A \u2212 B")
                checked: bar.compare.showDifference
                enabled: bar.compare.ready
                onToggled: bar.compare.showDifference = checked
            }
            Label {
                visible: !bar.compare.ready
                text: bar.compare.prompt
                color: Theme.textSecondary
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Item {
                visible: bar.compare.ready
                Layout.fillWidth: true
            }
            IconButton {
                id: moreButton
                iconName: "ellipsis"
                tip: qsTr("More compare actions")
                onClicked: moreMenu.open()
                Menu {
                    id: moreMenu
                    y: moreButton.height
                    MenuItem {
                        text: qsTr("Keep difference as a trace")
                        enabled: bar.compare.ready
                        onTriggered: bar.compare.keepDifference()
                    }
                }
            }
            Button {
                text: qsTr("Done")
                onClicked: bar.compare.done()
                ToolTip.visible: hovered
                ToolTip.delay: 700
                ToolTip.text: qsTr("Leave Compare (Esc)")
            }
        }
    }
}
