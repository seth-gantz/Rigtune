// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The Traces panel (DESIGN.md §5.6): LIVE and SNAPSHOTS sections, one row
// per trace, the selection that drives the Inspector, and the multi-select
// action bar.
Pane {
    id: panel

    required property AppViewModel app
    readonly property TracesViewModel traces: app.traces
    signal requestDelete(var rows)

    // the row whose name is being edited, or -1
    property int renaming: -1
    // the row of a snapshot just stored, flashed for a moment (§5.1)
    property int flashRow: -1

    function focusFirst() {
        list.forceActiveFocus(Qt.TabFocusReason)
    }
    function renameCurrent() {
        if (traces.currentIndex >= 0) {
            list.positionViewAtIndex(traces.currentIndex, ListView.Contain)
            renaming = traces.currentIndex
        }
    }

    padding: 0
    background: Rectangle {
        color: Theme.panel
    }

    Accessible.role: Accessible.Pane
    Accessible.name: qsTr("Traces")

    Connections {
        target: panel.traces
        function onSnapshotStored(row, name) {
            panel.flashRow = row
            list.positionViewAtIndex(row, ListView.Contain)
            flashTimer.restart()
        }
    }
    Timer {
        id: flashTimer
        interval: 1500
        onTriggered: panel.flashRow = -1
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // TRACES  [+ New ▾]
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 6
            Layout.preferredHeight: 40
            Heading {
                text: qsTr("Traces")
                Layout.fillWidth: true
            }
            IconButton {
                id: newButton
                iconName: "plus"
                text: qsTr("New")
                tip: qsTr("New measurement or import")
                onClicked: newMenu.popup(newButton, 0, newButton.height)
                Menu {
                    id: newMenu
                    CommandMenuItem {
                        app: panel.app
                        commandId: "measure.new"
                        text: qsTr("New measurement")
                        shortcutText: panel.app.commands.shortcutText("measure.new")
                    }
                    CommandMenuItem {
                        app: panel.app
                        commandId: "file.import"
                        text: qsTr("Import file…")
                        shortcutText: panel.app.commands.shortcutText("file.import")
                    }
                    onAboutToShow: {
                        for (let i = 0; i < count; ++i)
                            itemAt(i).revision++
                    }
                }
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: panel.traces
            currentIndex: panel.traces.currentIndex
            keyNavigationEnabled: false
            boundsBehavior: Flickable.StopAtBounds
            focus: true
            activeFocusOnTab: true
            ScrollBar.vertical: ScrollBar {}

            Accessible.role: Accessible.List
            Accessible.name: qsTr("Traces")

            section.property: "section"
            section.criteria: ViewSection.FullString
            section.delegate: SectionHeader {
                required property string section
                width: ListView.view.width
                title: section === "live" ? qsTr("Live") : qsTr("Snapshots")
                showHiddenButton: section === "snapshots" || panel.traces.snapshotCount === 0
                traces: panel.traces
            }

            delegate: TraceRow {
                width: ListView.view.width
                app: panel.app
                renaming: panel.renaming === index
                flashing: panel.flashRow === index
                onRenameStarted: panel.renaming = index
                onRenameFinished: {
                    panel.renaming = -1
                    list.forceActiveFocus()
                }
                onRequestDelete: (rows) => panel.requestDelete(rows)
                onDragTo: (target) => {
                    if (panel.traces.move(index, target))
                        list.currentIndex = target
                }
                rowAt: (y) => list.indexAt(10, list.contentY + y)
            }

            // with no snapshot rows the section has no header of its own
            footer: ColumnLayout {
                width: list.width
                spacing: 8
                SectionHeader {
                    visible: panel.traces.snapshotCount === 0
                    Layout.fillWidth: true
                    title: qsTr("Snapshots")
                    showHiddenButton: true
                    traces: panel.traces
                }
                Label {
                    visible: panel.traces.snapshotCount === 0
                    text: qsTr("Snapshots you store (S) appear here. Store one before you change the EQ, to compare later.")
                    wrapMode: Text.Wrap
                    color: Theme.textSecondary
                    Layout.fillWidth: true
                    Layout.leftMargin: 12
                    Layout.rightMargin: 12
                }
                Button {
                    visible: panel.traces.snapshotCount === 0
                    text: qsTr("Store snapshot")
                    icon.source: "qrc:/icons/camera.svg"
                    icon.width: 16
                    icon.height: 16
                    enabled: panel.traces.liveCount > 0
                    Layout.leftMargin: 12
                    onClicked: panel.app.commands.trigger("measure.store")
                }
                Item {
                    Layout.preferredHeight: 8
                }
            }

            Keys.onUpPressed: (event) => {
                if (event.modifiers & Qt.AltModifier)
                    panel.app.commands.trigger("traces.moveUp")
                else if (event.modifiers & Qt.ShiftModifier)
                    panel.traces.select(Math.max(0, panel.traces.currentIndex - 1), TracesViewModel.Range)
                else
                    panel.traces.selectPrevious()
                list.positionViewAtIndex(panel.traces.currentIndex, ListView.Contain)
            }
            Keys.onDownPressed: (event) => {
                if (event.modifiers & Qt.AltModifier)
                    panel.app.commands.trigger("traces.moveDown")
                else if (event.modifiers & Qt.ShiftModifier)
                    panel.traces.select(Math.min(panel.traces.count - 1, panel.traces.currentIndex + 1), TracesViewModel.Range)
                else
                    panel.traces.selectNext()
                list.positionViewAtIndex(panel.traces.currentIndex, ListView.Contain)
            }
            Keys.onPressed: (event) => {
                if (event.matches(StandardKey.SelectAll)) {
                    panel.traces.selectAll()
                    event.accepted = true
                } else if (event.key === Qt.Key_Escape && panel.traces.selectionCount > 1) {
                    panel.traces.select(panel.traces.currentIndex)
                    event.accepted = true
                }
            }
        }

        // the multi-select action bar
        Rectangle {
            visible: panel.traces.selectionCount >= 2
            Layout.fillWidth: true
            Layout.preferredHeight: barColumn.implicitHeight + 16
            color: Theme.window
            Rectangle {
                width: parent.width
                height: 1
                color: Theme.grid
            }
            ColumnLayout {
                id: barColumn
                anchors.fill: parent
                anchors.margins: 8
                spacing: 6
                Label {
                    text: qsTr("%n selected", "", panel.traces.selectionCount)
                    color: Theme.textSecondary
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 4
                    Button {
                        text: qsTr("Average")
                        onClicked: panel.app.commands.trigger("measure.average")
                        ToolTip.visible: hovered
                        ToolTip.delay: 700
                        ToolTip.text: qsTr("Make an Average trace of the selected traces")
                    }
                    Button {
                        text: qsTr("Compare")
                        // Compare is Phase 4 (D50)
                        enabled: panel.app.commands.isEnabled("measure.compare")
                        onClicked: panel.app.commands.trigger("measure.compare")
                        ToolTip.visible: hovered
                        ToolTip.delay: 700
                        ToolTip.text: qsTr("Comes in a later version.")
                    }
                    Button {
                        text: qsTr("Hide")
                        onClicked: panel.app.commands.trigger("traces.hide")
                    }
                    Button {
                        text: qsTr("Delete")
                        icon.source: "qrc:/icons/trash-2.svg"
                        icon.width: 16
                        icon.height: 16
                        onClicked: panel.requestDelete(panel.traces.selectedRows())
                    }
                }
            }
        }
    }
}
