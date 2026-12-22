// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The window's dialogs (DESIGN.md §3, §11, §12, §13, §15, §16): the
// command palette, the shortcut sheet, About, Preferences, Calibrate SPL,
// the preset name and Manage presets, the file dialogs (sessions, import
// and its "Which column is which?" step, export), the unsaved-changes and
// delete questions, and the recovery prompt.
Item {
    id: host

    required property AppViewModel app

    readonly property bool anyOpen: commandPalette.opened || sheet.opened || about.opened || preferences.opened
                                    || wavelength.opened
                                    || unsaved.opened || recovery.opened || confirm.opened || message.opened
                                    || calibrateSpl.opened || presetName.opened || managePresets.opened
                                    || importColumns.opened

    function openPalette() { commandPalette.open() }
    function openSheet() { sheet.open() }
    function openAbout() { about.open() }
    function openWavelength() { wavelength.open() }
    function openPreferences() { preferences.open() }
    function openRecovery() { recovery.open() }
    function openFile() { openDialog.open() }
    function exportOsm() { exportOsmDialog.open() }
    function importFile() { importDialog.open() }
    // §15: the formats the snapshot at `row` has data for
    function exportSnapshot(row) {
        const formats = app.importExport.exportFormats(row)
        if (formats.length === 0)
            return
        exportSnapshotDialog.row = row
        exportSnapshotDialog.formats = formats
        exportSnapshotDialog.open()
    }
    // §15: `write(url)` grabs and writes the plots
    function exportImage(write) {
        exportImageDialog.write = write
        exportImageDialog.open()
    }
    function openCalibrateSpl() { calibrateSpl.open() }
    // §13. `kind` < 0: the tab it showed last.
    function openManagePresets(kind) { managePresets.openOn(kind) }
    // Asks for a new preset's name, then runs `then(name)`.
    function askPresetName(kind, title, then) {
        presetName.ask(kind, title, app.presets.suggestedName(kind), "", then)
    }

    // Saves under a new name, then runs `then` (may be null).
    function saveFile(then) {
        saveDialog.then = then
        // after an .osm file, its name in this app's format (§15)
        if (app.session.suggestedFile.toString() !== "")
            saveDialog.selectedFile = app.session.suggestedFile
        saveDialog.open()
    }

    // Runs `action` once the session's changes are saved or let go (§16.4).
    function whenSaved(action) {
        if (!app.session.modified) {
            action()
            return
        }
        unsaved.action = action
        unsaved.open()
    }

    // Deletes rows, asking first when computed traces use them (§5.6).
    function confirmDelete(rows) {
        if (rows.length === 0)
            return
        const question = app.traces.deleteQuestion(rows)
        if (question === "") {
            app.traces.remove(rows)
            return
        }
        confirm.rows = rows
        confirm.text = question
        confirm.open()
    }

    Connections {
        target: host.app.session
        function onError(text) {
            message.text = text
            message.open()
        }
    }
    Connections {
        target: host.app.importExport
        function onAskColumns(file, preview, columns) {
            importColumns.ask(file, preview, columns)
        }
    }


    CommandPalette {
        id: commandPalette
        objectName: "commandPalette"
        app: host.app
    }

    ShortcutSheet {
        id: sheet
        objectName: "shortcutSheet"
        app: host.app
    }

    AboutDialog {
        id: about
        app: host.app
    }
    WavelengthDialog {
        id: wavelength
        objectName: "wavelengthDialog"
        app: host.app
    }

    PreferencesDialog {
        id: preferences
        app: host.app
    }

    CalibrateSplDialog {
        id: calibrateSpl
        app: host.app
    }

    PresetNameDialog {
        id: presetName
        app: host.app
    }
    ManagePresetsDialog {
        id: managePresets
        app: host.app
    }
    ImportColumnsDialog {
        id: importColumns
        app: host.app
    }

    FileDialog {
        id: openDialog
        title: qsTr("Open session")
        fileMode: FileDialog.OpenFile
        nameFilters: host.app.session.openNameFilters
        onAccepted: host.app.session.open(selectedFile)
    }
    FileDialog {
        id: saveDialog
        property var then: null
        title: qsTr("Save session")
        fileMode: FileDialog.SaveFile
        nameFilters: host.app.session.nameFilters
        defaultSuffix: host.app.session.defaultSuffix
        onAccepted: {
            if (host.app.session.saveAs(selectedFile) && then)
                then()
            then = null
        }
        onRejected: then = null
    }
    // File ▸ Export ▸ Session as OSM 1.5 file (§15)
    FileDialog {
        id: exportOsmDialog
        title: qsTr("Export session as OSM 1.5 file")
        fileMode: FileDialog.SaveFile
        nameFilters: host.app.session.osmNameFilters
        defaultSuffix: "osm"
        onAccepted: host.app.session.exportOsm(selectedFile)
    }
    // File ▸ Import (§15): the kind comes from the file
    FileDialog {
        id: importDialog
        title: qsTr("Import")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Transfer functions and impulse responses (*.txt *.csv *.cal *.frd *.wav)"),
            qsTr("All files (*)")]
        onAccepted: host.app.importExport.importFile(selectedFile)
    }
    // File ▸ Export ▸ Snapshot (§15)
    FileDialog {
        id: exportSnapshotDialog
        property int row: -1
        property var formats: []
        title: qsTr("Export snapshot")
        fileMode: FileDialog.SaveFile
        nameFilters: formats.map(format => format.filter)
        onAccepted: {
            const format = formats[Math.max(0, Math.min(selectedNameFilter.index, formats.length - 1))]
            host.app.importExport.exportSnapshot(row, selectedFile, format.suffix)
        }
    }
    // File ▸ Export ▸ Plot image (§15)
    FileDialog {
        id: exportImageDialog
        property var write: null
        title: qsTr("Export plot image")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("PNG image (*.png)")]
        defaultSuffix: "png"
        onAccepted: {
            if (write)
                write(selectedFile)
        }
    }

    // §16.4: [Save] [Don't save] [Cancel]
    AppDialog {
        id: unsaved
        objectName: "unsavedDialog"
        property var action: null
        title: qsTr("Unsaved changes")
        width: 440
        Label {
            text: qsTr("Save changes to '%1' before closing?").arg(host.app.session.title)
            wrapMode: Text.Wrap
            width: parent.width
        }
        footer: DialogButtonBox {
            Button {
                text: qsTr("Save")
                highlighted: true
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            Button {
                text: qsTr("Don't save")
                DialogButtonBox.buttonRole: DialogButtonBox.DestructiveRole
            }
            Button {
                text: qsTr("Cancel")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            onClicked: (button) => {
                const role = button.DialogButtonBox.buttonRole
                const action = unsaved.action
                unsaved.action = null
                unsaved.close()
                if (role === DialogButtonBox.AcceptRole) {
                    if (host.app.session.save())
                        action()
                    else
                        host.saveFile(action)
                } else if (role === DialogButtonBox.DestructiveRole) {
                    action()
                }
            }
        }
    }

    // §3: after a crash
    AppDialog {
        id: recovery
        title: qsTr("Restore session?")
        width: 460
        closePolicy: Popup.NoAutoClose
        Label {
            text: qsTr("%1 closed unexpectedly. Restore the session from %2?")
                    .arg(host.app.appName).arg(host.app.session.recoveryTime)
            wrapMode: Text.Wrap
            width: parent.width
        }
        footer: DialogButtonBox {
            Button {
                text: qsTr("Restore")
                highlighted: true
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            Button {
                text: qsTr("Start fresh")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
        onAccepted: host.app.session.restoreRecovery()
        onRejected: host.app.session.discardRecovery()
    }

    // §5.6: "Average 1 uses Main L. Delete both?"
    AppDialog {
        id: confirm
        property var rows: []
        property string text
        title: qsTr("Delete traces?")
        width: 420
        Label {
            text: confirm.text
            wrapMode: Text.Wrap
            width: parent.width
        }
        footer: DialogButtonBox {
            Button {
                text: qsTr("Delete")
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            Button {
                text: qsTr("Cancel")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
        onAccepted: host.app.traces.remove(rows)
    }

    // errors from saving and opening
    AppDialog {
        id: message
        property string text
        title: qsTr("Something went wrong")
        width: 420
        standardButtons: Dialog.Ok
        Label {
            text: message.text
            wrapMode: Text.Wrap
            width: parent.width
        }
    }
}
