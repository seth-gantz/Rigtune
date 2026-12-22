// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The command palette (DESIGN.md §11): a 560 px box with a search field and
// the matching commands, each with its shortcut. Disabled commands are
// listed greyed out with the reason. ↑/↓ move, Enter runs, Esc closes.
AppPopup {
    id: commandPalette
    accessibleName: qsTr("Command palette")

    required property AppViewModel app
    property var results: []

    parent: Overlay.overlay
    x: Math.round((parent.width - width) / 2)
    y: Math.round(parent.height * 0.12)
    width: 560
    height: Math.min(parent.height * 0.7, 480)
    padding: 0
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    function search() {
        // An empty query lists Recent, then every command grouped by menu,
        // under headings. A query ranks the matches best first (§11), so
        // headings would repeat as the menus interleave: none then.
        const found = app.commands.search(field.text)
        const grouped = field.text.trim() === ""
        for (const entry of found)
            entry.group = !grouped ? "" : entry.recent ? qsTr("Recent") : entry.menu
        results = found
        list.currentIndex = results.findIndex(r => r.enabled)
    }
    function run(index) {
        const entry = results[index]
        if (!entry || !entry.enabled)
            return
        close()
        // after the popup has closed, so a command that opens a dialog
        // gets the focus
        Qt.callLater(() => app.commands.trigger(entry.commandId))
    }
    function step(delta) {
        let i = list.currentIndex
        for (let n = 0; n < results.length; ++n) {
            i = (i + delta + results.length) % results.length
            if (results[i].enabled)
                break
        }
        list.currentIndex = i
        list.positionViewAtIndex(i, ListView.Contain)
    }

    onAboutToShow: {
        field.text = ""
        app.commands.refresh()
        search()
        field.forceActiveFocus()
    }

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.grid
        radius: 8
    }

    contentItem: ColumnLayout {
        spacing: 0

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 10
            spacing: 8
            Icon {
                iconName: "search"
                size: 18
                color: Theme.textSecondary
            }
            TextField {
                id: field
                Layout.fillWidth: true
                placeholderText: qsTr("Search commands, layouts, signals, traces…")
                background: null
                font.pixelSize: Theme.bodySize + 2
                Accessible.name: qsTr("Search commands")
                onTextEdited: commandPalette.search()
                Keys.onUpPressed: commandPalette.step(-1)
                Keys.onDownPressed: commandPalette.step(1)
                Keys.onReturnPressed: commandPalette.run(list.currentIndex)
                Keys.onEnterPressed: commandPalette.run(list.currentIndex)
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Theme.grid
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: commandPalette.results
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            Accessible.role: Accessible.List
            Accessible.name: qsTr("Commands")

            delegate: Column {
                id: entry
                required property var modelData
                required property int index
                readonly property bool firstOfGroup: index === 0 || commandPalette.results[index - 1].group !== modelData.group
                width: ListView.view.width

                // the group heading, above the group's first row
                Label {
                    visible: entry.firstOfGroup && entry.modelData.group !== ""
                    text: entry.modelData.group
                    leftPadding: 14
                    topPadding: 8
                    bottomPadding: 2
                    color: Theme.textSecondary
                    font.pixelSize: Theme.headingSize
                    font.capitalization: Font.AllUppercase
                    font.letterSpacing: 1
                }

                ItemDelegate {
                    id: row
                    readonly property var modelData: entry.modelData
                    width: entry.width
                    height: 34
                    enabled: modelData.enabled
                    highlighted: entry.ListView.isCurrentItem
                    onClicked: commandPalette.run(entry.index)
                    Accessible.name: modelData.text + (modelData.enabled ? "" : ", " + modelData.reason)
                    contentItem: RowLayout {
                        spacing: 12
                        Label {
                            text: row.modelData.text
                            color: row.enabled ? (row.highlighted ? row.palette.highlightedText : Theme.textPrimary) : Theme.textSecondary
                            elide: Text.ElideRight
                            Layout.fillWidth: !reason.visible
                        }
                        Label {
                            id: reason
                            visible: !row.modelData.enabled && row.modelData.reason !== ""
                            text: "\u2014 " + row.modelData.reason
                            color: Theme.textSecondary
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            visible: row.modelData.shortcut !== ""
                            text: row.modelData.shortcut
                            color: row.highlighted ? row.palette.highlightedText : Theme.textSecondary
                        }
                    }
                }
            }
        }

        Label {
            visible: commandPalette.results.length === 0
            text: qsTr("No command matches '%1'.").arg(field.text)
            color: Theme.textSecondary
            Layout.margins: 16
        }
    }
}
