// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The test signal's settings popover (DESIGN.md §5.1): sine frequency,
// sweep range and duration, output channels and even-channel polarity.
AppPopup {
    id: popup
    accessibleName: qsTr("%1 settings").arg(popup.generator.typeName)

    required property GeneratorViewModel generator

    width: 320
    padding: 16
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.grid
        radius: 6
    }

    contentItem: ColumnLayout {
        spacing: 10

        Heading {
            text: qsTr("%1 settings").arg(popup.generator.typeName)
        }

        GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 8
            Layout.fillWidth: true

            Label {
                visible: popup.generator.hasFrequency
                text: qsTr("Frequency")
            }
            SpinBox {
                visible: popup.generator.hasFrequency
                from: GeneratorViewModel.MinFrequency
                to: GeneratorViewModel.MaxFrequency
                editable: true
                value: popup.generator.frequency
                onValueModified: popup.generator.frequency = value
                textFromValue: (value) => value + " Hz"
                valueFromText: (text) => parseInt(text)
                Layout.fillWidth: true
                Accessible.name: qsTr("Frequency")
            }
            RowLayout {
                visible: popup.generator.hasFrequency
                spacing: 6
                Layout.columnSpan: 2
                Button {
                    objectName: "octaveDown"
                    text: qsTr("Octave down")
                    enabled: popup.generator.frequency / 2 >= GeneratorViewModel.MinFrequency
                    onClicked: popup.generator.octaveDown()
                    Layout.fillWidth: true
                }
                Button {
                    objectName: "octaveUp"
                    text: qsTr("Octave up")
                    enabled: popup.generator.frequency * 2 <= GeneratorViewModel.MaxFrequency
                    onClicked: popup.generator.octaveUp()
                    Layout.fillWidth: true
                }
            }

            Label {
                visible: popup.generator.hasSweep
                text: qsTr("From")
            }
            SpinBox {
                visible: popup.generator.hasSweep
                from: GeneratorViewModel.MinFrequency
                to: GeneratorViewModel.MaxFrequency
                editable: true
                value: popup.generator.startFrequency
                onValueModified: popup.generator.startFrequency = value
                textFromValue: (value) => value + " Hz"
                valueFromText: (text) => parseInt(text)
                Layout.fillWidth: true
                Accessible.name: qsTr("Sweep start frequency")
            }
            Label {
                visible: popup.generator.hasSweep
                text: qsTr("To")
            }
            SpinBox {
                visible: popup.generator.hasSweep
                from: GeneratorViewModel.MinFrequency
                to: GeneratorViewModel.MaxFrequency
                editable: true
                value: popup.generator.endFrequency
                onValueModified: popup.generator.endFrequency = value
                textFromValue: (value) => value + " Hz"
                valueFromText: (text) => parseInt(text)
                Layout.fillWidth: true
                Accessible.name: qsTr("Sweep end frequency")
            }
            Label {
                visible: popup.generator.hasSweep
                text: qsTr("Duration")
            }
            SpinBox {
                visible: popup.generator.hasSweep
                // tenths of a second
                from: 1
                to: 600
                editable: true
                value: Math.round(popup.generator.duration * 10)
                onValueModified: popup.generator.duration = value / 10
                textFromValue: (value) => (value / 10).toFixed(1) + " s"
                valueFromText: (text) => Math.round(parseFloat(text) * 10)
                Layout.fillWidth: true
                Accessible.name: qsTr("Sweep duration")
            }
        }

        Label {
            text: qsTr("Outputs")
            color: Theme.textSecondary
        }
        Label {
            visible: popup.generator.outputNames.length === 0
            text: qsTr("No output channels. Pick an interface in Setup.")
            color: Theme.textSecondary
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Flow {
            spacing: 4
            Layout.fillWidth: true
            Repeater {
                model: popup.generator.outputNames
                CheckBox {
                    required property int index
                    required property string modelData
                    text: modelData
                    checked: popup.generator.outputs[index] === true
                    onToggled: {
                        const list = popup.generator.outputs
                        list[index] = checked
                        popup.generator.outputs = list
                    }
                }
            }
        }
        CheckBox {
            text: qsTr("Invert polarity on even outputs")
            // OSM's "even inv": true inverts outputs 2, 4, 6…
            checked: popup.generator.evenPolarity
            onToggled: popup.generator.evenPolarity = checked
        }
    }
}
