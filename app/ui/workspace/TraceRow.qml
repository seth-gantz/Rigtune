// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// One row of the Traces panel (DESIGN.md §5.6): drag handle, colour swatch,
// name (double-click or F2 renames it in place), quality badge, show/hide
// eye and the ⋯ menu; the selected row also shows the delete button.
Rectangle {
    id: row

    required property AppViewModel app
    required property int index
    required property string name
    required property color traceColor
    required property int kind
    required property string kindLabel
    required property string section
    required property bool shown
    required property bool listed
    required property bool selected
    required property bool current
    required property int quality
    required property int qualityPercent
    required property bool rtaOnly
    required property bool paused
    required property bool editable
    required property string accessibleText
    required property int slot
    required property string group   // "Group / Inner group" for a member of an OSM group (D67)

    property bool renaming: false
    property bool flashing: false
    // the list's row at a y in the list's own coordinates
    property var rowAt: (y) => -1
    signal renameStarted
    signal renameFinished
    signal requestDelete(var rows)
    signal dragTo(int target)

    readonly property TracesViewModel traces: app.traces
    readonly property bool live: section === "live"

    visible: listed
    height: listed ? 36 : 0
    color: selected ? Qt.alpha(Theme.accent, Theme.dark ? 0.22 : 0.16)
                    : hover.hovered ? Qt.alpha(Theme.textPrimary, 0.06) : "transparent"
    border.width: flashing ? 2 : 0
    border.color: Theme.accent
    opacity: shown ? 1 : 0.55

    Accessible.role: Accessible.ListItem
    Accessible.name: accessibleText
    Accessible.selectable: true
    Accessible.selected: selected

    HoverHandler {
        id: hover
        onHoveredChanged: {
            if (hovered)
                row.traces.hoveredIndex = row.index
            else if (row.traces.hoveredIndex === row.index)
                row.traces.hoveredIndex = -1
        }
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: (mouse) => row.ListView.view.forceActiveFocus(Qt.MouseFocusReason)
        onClicked: (mouse) => {
            if (mouse.button === Qt.RightButton) {
                if (!row.selected)
                    row.traces.select(row.index)
                traceMenu.popup()
                return
            }
            const mode = (mouse.modifiers & Qt.ShiftModifier) ? TracesViewModel.Range
                       : (mouse.modifiers & Qt.ControlModifier) ? TracesViewModel.Toggle
                       : TracesViewModel.Single
            row.traces.select(row.index, mode)
        }
        onDoubleClicked: (mouse) => {
            if (mouse.button === Qt.LeftButton)
                row.renameStarted()
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 2
        anchors.rightMargin: 4
        spacing: 3

        // drag handle: reorders within the section (Alt+↑/↓ does the same)
        Icon {
            iconName: "grip-vertical"
            color: Theme.textSecondary
            opacity: hover.hovered || handle.pressed ? 0.8 : 0.35
            Layout.alignment: Qt.AlignVCenter
            MouseArea {
                id: handle
                anchors.fill: parent
                anchors.margins: -4
                cursorShape: Qt.SizeVerCursor
                onPositionChanged: (mouse) => {
                    if (!pressed)
                        return
                    const p = mapToItem(row.ListView.view, mouse.x, mouse.y)
                    const target = row.rowAt(p.y)
                    if (target >= 0 && target !== row.index)
                        row.dragTo(target)
                }
            }
        }

        // colour swatch: the palette popover (§9.3)
        Rectangle {
            id: swatch
            Layout.preferredWidth: 14
            Layout.preferredHeight: 14
            radius: 7
            color: row.shown ? row.traceColor : "transparent"
            border.width: 2
            border.color: row.traceColor
            Layout.alignment: Qt.AlignVCenter
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Colour of %1").arg(row.name)
            MouseArea {
                anchors.fill: parent
                anchors.margins: -4
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    colours.active = true
                    colours.item.open()
                }
            }
            // made on first use: most rows never open it
            Loader {
                id: colours
                active: false
                y: swatch.height + 4
                sourceComponent: ColourPopover {
                    traces: row.traces
                    traceRow: row.index
                    slot: row.slot
                }
            }
        }

        // a member of an OSM group: the group first, quieter, and the "/"
        // always shown (D67). Short of room, the layout shrinks the group
        // and the name alike, the group to no less than a few letters.
        Label {
            objectName: "traceGroup"
            visible: !row.renaming && row.group !== ""
            text: row.group
            elide: Text.ElideRight
            color: Theme.textSecondary
            // whole pixels: the layout rounds 88.4 down to 88, which elides
            Layout.fillWidth: true
            Layout.preferredWidth: Math.ceil(implicitWidth)
            Layout.maximumWidth: Math.ceil(implicitWidth)
            Layout.minimumWidth: Math.min(Math.ceil(implicitWidth), 40)
            Layout.alignment: Qt.AlignVCenter
        }
        Label {
            objectName: "traceGroupSeparator"
            visible: !row.renaming && row.group !== ""
            text: "/"
            color: Theme.textSecondary
            Layout.alignment: Qt.AlignVCenter
        }
        // name, or the in-place editor
        Label {
            objectName: "traceName"
            visible: !row.renaming
            text: row.name + (row.shown ? "" : "  " + qsTr("(hidden)"))
            elide: Text.ElideRight
            color: row.shown ? Theme.textPrimary : Theme.textSecondary
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
        }
        TextField {
            id: editor
            visible: row.renaming
            Layout.fillWidth: true
            Layout.preferredHeight: 28
            selectByMouse: true
            Accessible.name: qsTr("Name")
            onVisibleChanged: {
                if (visible) {
                    text = row.name
                    selectAll()
                    forceActiveFocus()
                }
            }
            // A hidden item keeps the keyboard focus, and the list's focus
            // scope would hand it back to the editor: it lets go first, or
            // the single-key shortcuts stay off after a rename.
            function finish() {
                focus = false
                row.renameFinished()
            }
            onAccepted: {
                if (text.trim() !== "")
                    row.traces.rename(row.index, text.trim())
                finish()
            }
            Keys.onEscapePressed: finish()
            // Esc cancels the rename before the compare bar's Esc (D66)
            Keys.onShortcutOverride: (event) => event.accepted = event.key === Qt.Key_Escape
            onActiveFocusChanged: {
                if (!activeFocus && row.renaming)
                    row.renameFinished()
            }
        }

        // the quality badge, or "RTA" for a measurement without a reference
        QualityBadge {
            id: badge
            visible: !row.renaming && badge.hasContent
            quality: row.quality
            percent: row.qualityPercent
            rtaOnly: row.rtaOnly
            paused: row.paused
            Layout.alignment: Qt.AlignVCenter
        }

        IconButton {
            visible: row.selected && !row.renaming
            iconName: "trash-2"
            tip: qsTr("Delete (Delete)")
            implicitWidth: 24
            implicitHeight: 24
            onClicked: row.requestDelete(row.traces.selectedRows())
            Accessible.name: qsTr("Delete %1").arg(row.name)
        }
        IconButton {
            iconName: row.shown ? "eye" : "eye-off"
            tip: row.shown ? qsTr("Hide (H)") : qsTr("Show (H)")
            implicitWidth: 24
            implicitHeight: 24
            onClicked: row.traces.setVisible(row.index, !row.shown)
            Accessible.name: (row.shown ? qsTr("Hide %1") : qsTr("Show %1")).arg(row.name)
        }
        IconButton {
            iconName: "ellipsis"
            tip: qsTr("More actions")
            implicitWidth: 24
            implicitHeight: 24
            onClicked: {
                if (!row.selected)
                    row.traces.select(row.index)
                traceMenu.popup(this, 0, height)
            }
            Accessible.name: qsTr("More actions for %1").arg(row.name)
        }
    }

    Menu {
        id: traceMenu
        MenuItem {
            text: qsTr("Rename")
            onTriggered: row.renameStarted()
        }
        MenuItem {
            text: qsTr("Duplicate")
            onTriggered: row.traces.duplicate(row.index)
        }
        MenuItem {
            visible: row.live
            height: visible ? implicitHeight : 0
            text: qsTr("Store snapshot")
            onTriggered: row.traces.storeSnapshot(row.index)
        }
        MenuItem {
            visible: row.kind === TracesViewModel.Live
            height: visible ? implicitHeight : 0
            text: row.paused ? qsTr("Resume") : qsTr("Pause")
            onTriggered: row.traces.setPaused(row.index, !row.paused)
        }
        MenuItem {
            visible: row.kind === TracesViewModel.Live
            height: visible ? implicitHeight : 0
            enabled: !row.rtaOnly
            text: qsTr("Find delay")
            onTriggered: {
                row.traces.select(row.index)
                row.app.commands.trigger("measure.findDelay")
            }
        }
        MenuItem {
            visible: row.kind === TracesViewModel.Snapshot
            height: visible ? implicitHeight : 0
            text: qsTr("Export…")
            onTriggered: {
                row.traces.select(row.index)
                row.app.commands.trigger("file.exportSnapshot")
            }
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Delete")
            onTriggered: row.requestDelete(row.selected ? row.traces.selectedRows() : [row.index])
        }
    }
}
