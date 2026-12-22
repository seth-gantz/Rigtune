// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The shortcut sheet (DESIGN.md §12), F1 or ?: generated from the command
// registry that also registers the shortcuts, so it cannot go out of date.
// Searchable; grouped as the design's table. Export PDF writes the whole
// sheet for printing (D72).
AppPopup {
    id: sheet
    accessibleName: qsTr("Keyboard shortcuts")

    required property AppViewModel app
    property var rows: []

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent.width - 80, 640)
    height: Math.min(parent.height - 80, 640)
    padding: 0
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    function filter() {
        rows = app.commands.sheet(field.text)
    }
    onAboutToShow: {
        field.text = ""
        filter()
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
            Layout.margins: 12
            spacing: 8
            Label {
                text: qsTr("Keyboard shortcuts")
                font.pixelSize: Theme.bodySize + 4
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            TextField {
                id: field
                placeholderText: qsTr("Search")
                Layout.preferredWidth: 200
                Accessible.name: qsTr("Search shortcuts")
                onTextEdited: sheet.filter()
            }
            IconButton {
                objectName: "exportSheet"
                iconName: "download"
                text: qsTr("Export PDF")
                tip: qsTr("Save every shortcut as a PDF, to print or keep")
                onClicked: pdfDialog.open()
            }
            IconButton {
                iconName: "x"
                tip: qsTr("Close")
                onClicked: sheet.close()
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
            model: sheet.rows
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            activeFocusOnTab: true
            Accessible.role: Accessible.Table
            Accessible.name: qsTr("Keyboard shortcuts")

            delegate: Column {
                id: entry
                required property var modelData
                required property int index
                readonly property bool firstOfGroup: index === 0 || sheet.rows[index - 1].group !== modelData.group
                width: ListView.view.width

                Heading {
                    visible: entry.firstOfGroup
                    text: entry.modelData.group
                    leftPadding: 16
                    topPadding: 12
                    bottomPadding: 4
                }
                // a long action wraps rather than lose its end
                RowLayout {
                    width: entry.width
                    spacing: 16
                    Accessible.role: Accessible.Row
                    Accessible.name: entry.modelData.keys + ": " + entry.modelData.action
                    Label {
                        text: entry.modelData.keys
                        font.weight: Font.DemiBold
                        Layout.preferredWidth: 180
                        Layout.leftMargin: 16
                        Layout.alignment: Qt.AlignTop
                        topPadding: 5
                        bottomPadding: 5
                        wrapMode: Text.Wrap
                    }
                    Label {
                        text: entry.modelData.action
                        color: Theme.textSecondary
                        Layout.fillWidth: true
                        Layout.rightMargin: 16
                        Layout.alignment: Qt.AlignTop
                        topPadding: 5
                        bottomPadding: 5
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
        Label {
            visible: sheet.rows.length === 0
            text: qsTr("No shortcut matches '%1'.").arg(field.text)
            color: Theme.textSecondary
            Layout.margins: 16
        }
    }

    FileDialog {
        id: pdfDialog
        title: qsTr("Export keyboard shortcuts")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("PDF document (*.pdf)")]
        defaultSuffix: "pdf"
        onAccepted: sheet.app.commands.exportSheet(selectedFile)
    }
}
