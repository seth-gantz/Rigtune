// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// Import's "Which column is which?" step (DESIGN.md §15, D70): for a file
// of two evenly spaced columns, which may be FFT bins and their levels or
// an impulse response's time and amplitude. The first rows as they will be
// read, and the two layouts the import knows.
AppDialog {
    id: dialog

    required property AppViewModel app
    property url file
    property var preview: []
    property int columns: 2

    // the preview's values row by row, up to four columns (QML's
    // JavaScript has no flatMap, and lists from C++ are sequences)
    function cells(): list<string> {
        const shown = Math.min(columns, 4)
        let result = []
        for (const row of Array.from(preview))
            result = result.concat(Array.from(row).slice(0, shown))
        return result
    }

    function ask(file, preview, columns) {
        dialog.file = file
        dialog.preview = preview
        dialog.columns = columns
        transfer.checked = true
        open()
    }

    objectName: "importColumnsDialog"
    title: qsTr("Which column is which?")
    width: 460
    onOpened: transfer.forceActiveFocus()
    onAccepted: app.importExport.importAs(file, transfer.checked ? ImportExportViewModel.Transfer
                                                                 : ImportExportViewModel.Impulse)

    ColumnLayout {
        width: parent.width
        spacing: 10

        Label {
            text: qsTr("The first rows of %1:").arg(decodeURIComponent(dialog.file.toString().split("/").pop()))
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Frame {
            Layout.fillWidth: true
            padding: 8
            background: Rectangle {
                color: Theme.window
                border.color: Theme.grid
                radius: 4
            }
            GridLayout {
                objectName: "importPreview"
                width: parent.width
                columns: Math.max(1, Math.min(dialog.columns, 4))
                columnSpacing: 24
                rowSpacing: 2
                Repeater {
                    model: dialog.cells()
                    Label {
                        required property string modelData
                        text: modelData
                        font.features: { "tnum": 1 }
                        horizontalAlignment: Text.AlignRight
                    }
                }
            }
        }
        RadioButton {
            id: transfer
            objectName: "importAsTransfer"
            text: qsTr("Frequency (Hz) and magnitude (dB): a transfer function")
            Layout.fillWidth: true
        }
        RadioButton {
            id: impulse
            objectName: "importAsImpulse"
            text: qsTr("Time (ms) and amplitude: an impulse response")
            Layout.fillWidth: true
        }
    }

    footer: DialogButtonBox {
        Button {
            objectName: "importColumnsOk"
            text: qsTr("Import")
            highlighted: true
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        Button {
            text: qsTr("Cancel")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
}
