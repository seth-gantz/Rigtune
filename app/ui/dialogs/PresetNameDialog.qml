// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// A preset's name (DESIGN.md §13), for saving one or renaming one. A name
// another preset has is refused when renaming; saving replaces that
// preset, and the dialog says so first.
AppDialog {
    id: dialog

    required property AppViewModel app
    property int kind: PresetsViewModel.Io
    property string renaming: ""   // the preset being renamed, or empty
    property var then: null        // function (name)

    readonly property string name: field.text.trim()
    readonly property string problem: app.presets.nameProblem(kind, field.text, renaming)
    readonly property bool replaces: renaming === "" && problem === "" && app.presets.exists(kind, name)

    function ask(kind, title, suggested, renaming, then) {
        dialog.kind = kind
        dialog.title = title
        dialog.renaming = renaming
        dialog.then = then
        field.text = suggested
        open()
    }

    objectName: "presetNameDialog"
    width: 420
    onOpened: {
        field.selectAll()
        field.forceActiveFocus()
    }
    onAccepted: {
        const action = then
        then = null
        if (action && problem === "")
            action(name)
    }
    onRejected: then = null

    ColumnLayout {
        width: parent.width
        spacing: 8

        Label {
            text: qsTr("Name")
        }
        TextField {
            id: field
            objectName: "presetNameField"
            selectByMouse: true
            Layout.fillWidth: true
            Accessible.name: qsTr("Preset name")
            onAccepted: {
                if (dialog.problem === "")
                    dialog.accept()
            }
        }
        Label {
            // nothing typed: the disabled button says enough
            text: dialog.name === "" ? ""
                : dialog.problem !== "" ? dialog.problem
                : dialog.replaces ? qsTr("A preset with this name exists. Saving replaces it.") : ""
            visible: text !== ""
            color: dialog.problem !== "" ? Theme.warningText : Theme.textSecondary
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Accessible.role: Accessible.AlertMessage
        }
    }

    footer: DialogButtonBox {
        Button {
            objectName: "presetNameOk"
            text: dialog.renaming !== "" ? qsTr("Rename") : dialog.replaces ? qsTr("Replace") : qsTr("Save")
            highlighted: true
            enabled: dialog.problem === ""
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        Button {
            text: qsTr("Cancel")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
}
