// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// Manage presets (DESIGN.md §13): the saved presets of each kind, with
// Rename, Duplicate, Delete, Import and Export, and for I/O presets the one
// used at start-up. Built-in presets can't change, so they aren't listed
// (D69).
AppDialog {
    id: dialog

    required property AppViewModel app
    readonly property PresetsViewModel presets: app.presets
    readonly property int kind: tabs.currentIndex
    readonly property var names: kind === PresetsViewModel.Io ? presets.ioNames
                               : kind === PresetsViewModel.Layout ? presets.layoutNames
                               : presets.analysisNames.slice(1)   // after Default
    readonly property string selected: list.currentIndex >= 0 && list.currentIndex < names.length
                                       ? names[list.currentIndex] : ""
    property string error: ""
    readonly property var kindNames: [qsTr("I/O"), qsTr("Layouts"), qsTr("Analysis")]

    // `kind` < 0: the tab it showed last
    function openOn(kind) {
        if (kind >= 0)
            tabs.currentIndex = kind
        error = ""
        open()
    }
    function select(name) {
        Qt.callLater(() => list.currentIndex = dialog.names.indexOf(name))
    }

    objectName: "managePresetsDialog"
    title: qsTr("Manage presets")
    width: 560
    standardButtons: Dialog.Close
    onOpened: list.forceActiveFocus()

    Connections {
        target: dialog.presets
        function onImported(kind, name) {
            dialog.error = ""
            tabs.currentIndex = kind
            dialog.select(name)
        }
        function onMessage(text) {
            if (dialog.opened)
                dialog.error = text
        }
    }

    ColumnLayout {
        width: parent.width
        spacing: 10

        TabBar {
            id: tabs
            Layout.fillWidth: true
            onCurrentIndexChanged: list.currentIndex = dialog.names.length > 0 ? 0 : -1
            Repeater {
                model: dialog.kindNames
                TabButton {
                    required property string modelData
                    text: modelData
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Frame {
                Layout.fillWidth: true
                Layout.preferredHeight: 240
                padding: 1
                background: Rectangle {
                    color: Theme.window
                    border.color: Theme.grid
                    radius: 4
                }
                ListView {
                    id: list
                    objectName: "presetList"
                    anchors.fill: parent
                    clip: true
                    model: dialog.names
                    activeFocusOnTab: true
                    keyNavigationEnabled: true
                    highlightMoveDuration: 0
                    Accessible.role: Accessible.List
                    Accessible.name: qsTr("%1 presets").arg(dialog.kindNames[dialog.kind])
                    delegate: ItemDelegate {
                        id: row
                        required property int index
                        required property string modelData
                        width: ListView.view.width
                        highlighted: ListView.isCurrentItem
                        text: modelData
                        onClicked: list.currentIndex = index
                        Accessible.name: dialog.kind === PresetsViewModel.Io && modelData === dialog.presets.startupPreset
                                         ? qsTr("%1, used at start-up").arg(modelData) : modelData
                        Label {
                            visible: dialog.kind === PresetsViewModel.Io && row.modelData === dialog.presets.startupPreset
                            anchors.right: parent.right
                            anchors.rightMargin: 10
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("at start-up")
                            color: Theme.textSecondary
                        }
                    }
                    Label {
                        visible: list.count === 0
                        anchors.centerIn: parent
                        width: parent.width - 32
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        color: Theme.textSecondary
                        text: qsTr("No saved presets of this kind.")
                    }
                }
            }

            // as wide as its widest button: the list takes the rest
            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                Layout.fillWidth: false
                spacing: 6
                Button {
                    objectName: "renamePreset"
                    text: qsTr("Rename…")
                    enabled: dialog.selected !== ""
                    Layout.fillWidth: true
                    onClicked: {
                        const from = dialog.selected
                        nameDialog.ask(dialog.kind, qsTr("Rename preset"), from, from, (name) => {
                            if (dialog.presets.rename(dialog.kind, from, name))
                                dialog.select(name)
                        })
                    }
                }
                Button {
                    objectName: "duplicatePreset"
                    text: qsTr("Duplicate")
                    enabled: dialog.selected !== ""
                    Layout.fillWidth: true
                    onClicked: {
                        const copy = dialog.presets.duplicate(dialog.kind, dialog.selected)
                        if (copy !== "")
                            dialog.select(copy)
                    }
                }
                Button {
                    objectName: "deletePreset"
                    text: qsTr("Delete…")
                    enabled: dialog.selected !== ""
                    Layout.fillWidth: true
                    onClicked: confirmDelete.open()
                }
                Button {
                    objectName: "exportPreset"
                    text: qsTr("Export…")
                    enabled: dialog.selected !== ""
                    Layout.fillWidth: true
                    onClicked: exportDialog.open()
                }
                Item {
                    Layout.preferredHeight: 12
                }
                Button {
                    objectName: "importPreset"
                    text: qsTr("Import…")
                    Layout.fillWidth: true
                    onClicked: importDialog.open()
                }
            }
        }

        CheckBox {
            objectName: "startupPreset"
            visible: dialog.kind === PresetsViewModel.Io
            enabled: dialog.selected !== ""
            text: qsTr("Use this preset when %1 starts").arg(dialog.app.appName)
            checked: dialog.selected !== "" && dialog.presets.startupPreset === dialog.selected
            onToggled: dialog.presets.startupPreset = checked ? dialog.selected : ""
        }
        Label {
            visible: dialog.error !== ""
            text: dialog.error
            color: Theme.warningText
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Accessible.role: Accessible.AlertMessage
        }
        Label {
            text: dialog.kind === PresetsViewModel.Layout
                  ? qsTr("The five built-in layouts can't be changed, so they aren't listed.")
                  : dialog.kind === PresetsViewModel.Analysis
                    ? qsTr("Default, the built-in preset, can't be changed, so it isn't listed.")
                    : qsTr("Setup saves an I/O preset at its last step.")
            color: Theme.textSecondary
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
    }

    PresetNameDialog {
        id: nameDialog
        app: dialog.app
    }

    AppDialog {
        id: confirmDelete
        title: qsTr("Delete preset?")
        width: 400
        Label {
            text: qsTr("Delete the preset '%1'? This can't be undone.").arg(dialog.selected)
            wrapMode: Text.Wrap
            width: parent.width
        }
        footer: DialogButtonBox {
            Button {
                objectName: "confirmDeletePreset"
                text: qsTr("Delete")
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            Button {
                text: qsTr("Cancel")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
        onAccepted: {
            const index = list.currentIndex
            if (dialog.presets.remove(dialog.kind, dialog.selected))
                Qt.callLater(() => list.currentIndex = Math.min(index, dialog.names.length - 1))
        }
    }

    FileDialog {
        id: importDialog
        title: qsTr("Import preset")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Preset files (*.json)"), qsTr("All files (*)")]
        onAccepted: dialog.presets.importFile(selectedFile)
    }
    FileDialog {
        id: exportDialog
        title: qsTr("Export preset")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("Preset files (*.json)")]
        defaultSuffix: "json"
        onAccepted: {
            if (!dialog.presets.exportFile(dialog.kind, dialog.selected, selectedFile))
                dialog.error = qsTr("Couldn't write the file.")
        }
    }
}
