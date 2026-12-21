// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// A snapshot in the Inspector (DESIGN.md §5.7): notes, gain and delay;
// Advanced holds polarity, flip magnitude and ignore coherence; then the
// read-only "Measured with" block (D46).
ColumnLayout {
    id: form

    required property AppViewModel app
    required property SnapshotViewModel snapshot
    readonly property SnapshotViewModel s: snapshot

    spacing: 10

    Heading {
        text: qsTr("Notes")
    }
    TextArea {
        id: notes
        text: form.s.notes
        placeholderText: qsTr("What changed before this snapshot?")
        wrapMode: TextEdit.Wrap
        Layout.fillWidth: true
        Layout.minimumHeight: 72
        Accessible.name: qsTr("Notes")
        onActiveFocusChanged: {
            if (!activeFocus && text !== form.s.notes)
                form.s.notes = text
        }
    }

    GridLayout {
        columns: 2
        columnSpacing: 8
        rowSpacing: 6
        Layout.fillWidth: true

        FormLabel {
            text: qsTr("Gain")
        }
        DecibelBox {
            decibels: form.s.gain
            onEdited: (decibels) => form.s.gain = decibels
            Layout.fillWidth: true
            Accessible.name: qsTr("Gain")
        }

        FormLabel {
            text: qsTr("Delay")
        }
        ColumnLayout {
            spacing: 2
            Layout.fillWidth: true
            SpinBox {
                // hundredths of a millisecond
                from: -100000
                to: 100000
                editable: true
                value: Math.round(form.s.delayMs * 100)
                onValueModified: form.s.delayMs = value / 100
                textFromValue: (v) => (v < 0 ? "\u2212" : "") + (Math.abs(v) / 100).toFixed(2) + " ms"
                valueFromText: (text) => Math.round(parseFloat(text.replace("\u2212", "-").replace(",", ".")) * 100)
                Layout.fillWidth: true
                Accessible.name: qsTr("Delay in milliseconds")
            }
            Label {
                text: form.s.delayText
                color: Theme.textSecondary
            }
        }
    }

    Button {
        flat: true
        text: qsTr("Advanced")
        icon.source: form.app.inspectorAdvancedOpen ? "qrc:/icons/chevron-down.svg" : "qrc:/icons/chevron-right.svg"
        icon.width: 16
        icon.height: 16
        onClicked: form.app.inspectorAdvancedOpen = !form.app.inspectorAdvancedOpen
        Accessible.name: qsTr("Advanced settings")
        Accessible.description: form.app.inspectorAdvancedOpen ? qsTr("expanded") : qsTr("collapsed")
    }
    ColumnLayout {
        visible: form.app.inspectorAdvancedOpen
        spacing: 0
        CheckBox {
            text: qsTr("Invert polarity")
            checked: form.s.polarity
            onToggled: form.s.polarity = checked
        }
        CheckBox {
            text: qsTr("Flip magnitude")
            checked: form.s.flipMagnitude
            onToggled: form.s.flipMagnitude = checked
        }
        CheckBox {
            text: qsTr("Ignore coherence")
            checked: form.s.ignoreCoherence
            onToggled: form.s.ignoreCoherence = checked
        }
    }

    Heading {
        visible: form.s.measuredWith !== ""
        text: qsTr("Measured with")
    }
    Label {
        visible: form.s.measuredWith !== ""
        text: form.s.measuredWith
        color: Theme.textSecondary
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }

    Button {
        objectName: "exportSnapshot"
        text: qsTr("Export…")
        onClicked: form.app.commands.trigger("file.exportSnapshot")
        ToolTip.visible: hovered
        ToolTip.delay: 700
        ToolTip.text: qsTr("Write this snapshot as osm, cal, txt, csv, frd or wav")
    }
}
