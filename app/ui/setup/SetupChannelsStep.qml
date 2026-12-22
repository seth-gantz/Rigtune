// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// Step ②: which input is which (DESIGN.md §6.2), with live meters, the
// test signal's outputs, the internal-reference option and a connection
// diagram drawn from the current choices. "Measure only" asks for the mic
// alone.
FocusScope {
    id: step

    required property SetupViewModel setup
    readonly property bool tune: setup.mode === SetupViewModel.TuneSystem
    property string filter: ""

    function firstOutput() {
        const outputs = setup.outputs
        for (let i = 0; i < outputs.length; ++i) {
            if (outputs[i])
                return i + 1
        }
        return 1
    }

    RowLayout {
        anchors.fill: parent
        spacing: 24

        // left: the question, the diagram, calibration
        ColumnLayout {
            Layout.preferredWidth: 250
            Layout.maximumWidth: 250
            Layout.fillHeight: true
            spacing: 14

            Label {
                text: step.tune ? qsTr("Which input is which?") : qsTr("Which input is the mic?")
                font.pixelSize: Theme.bodySize + 6
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            // How to connect
            Rectangle {
                visible: step.tune
                Layout.fillWidth: true
                Layout.preferredHeight: diagram.implicitHeight + 24
                color: Theme.window
                border.color: Theme.grid
                radius: 6
                Accessible.role: Accessible.Graphic
                Accessible.name: diagram.description
                ColumnLayout {
                    id: diagram
                    readonly property string description: step.setup.internalReference
                        ? qsTr("Out %1 to the mixer and speakers; internal reference; the mic to In %2.")
                            .arg(step.firstOutput()).arg(step.setup.micChannel + 1)
                        : qsTr("Out %1 to the mixer and speakers, and through a loopback cable to In %2, the reference; the mic to In %3.")
                            .arg(step.firstOutput()).arg(step.setup.referenceChannel + 1).arg(step.setup.micChannel + 1)
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6
                    Heading {
                        text: qsTr("How to connect")
                    }
                    // three short lines, to fit the 250 px column
                    Label {
                        text: qsTr("Out %1 ──▶ mixer, speakers").arg(step.firstOutput())
                        font.family: "monospace"
                        font.pixelSize: Theme.bodySize - 1
                    }
                    Label {
                        text: step.setup.internalReference
                              ? qsTr("Internal reference")
                              : qsTr("Out %1 ──▶ In %2  Reference\n      (loopback cable)").arg(step.firstOutput()).arg(step.setup.referenceChannel + 1)
                        color: step.setup.internalReference ? Theme.textSecondary : Theme.textPrimary
                        font.family: "monospace"
                        font.pixelSize: Theme.bodySize - 1
                    }
                    Label {
                        text: qsTr("mic   ──▶ In %1  Mic").arg(step.setup.micChannel + 1)
                        font.family: "monospace"
                        font.pixelSize: Theme.bodySize - 1
                    }
                }
            }

            RowLayout {
                spacing: 8
                Layout.fillWidth: true
                Label {
                    text: qsTr("Mic calibration file (optional)")
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Button {
                    text: qsTr("Load file…")
                    onClicked: calibrationDialog.open()
                }
            }
            Label {
                visible: step.setup.calibrationFile !== ""
                text: step.setup.calibrationFile
                color: Theme.textSecondary
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }

            Label {
                visible: step.setup.channelsError !== ""
                text: step.setup.channelsError
                color: Theme.criticalText
                wrapMode: Text.Wrap
                Layout.fillWidth: true
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
            Item {
                Layout.fillHeight: true
            }
        }

        // right: live meters with Mic / Reference, outputs
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8

            Label {
                text: qsTr("Live levels — tap the mic to see it move")
                color: Theme.textSecondary
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            TextField {
                visible: step.setup.meters.count > 8
                placeholderText: qsTr("Show inputs…")
                Layout.fillWidth: true
                onTextEdited: step.filter = text.toLowerCase()
                Accessible.name: qsTr("Filter inputs")
            }
            ButtonGroup {
                id: micGroup
            }
            ButtonGroup {
                id: referenceGroup
            }
            // A Repeater in a Flickable, not a ListView: the Tab order then
            // follows the rows (a ListView's follows the order it created
            // them in), and interfaces have tens of inputs, not thousands.
            Flickable {
                id: inputsView
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 120
                clip: true
                contentWidth: width
                contentHeight: inputsColumn.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                Accessible.role: Accessible.List
                Accessible.name: qsTr("Inputs")

                // keeps the row with the focus in view
                function reveal(row) {
                    const top = row.y
                    const bottom = row.y + row.height
                    if (top < contentY)
                        contentY = top
                    else if (bottom > contentY + height)
                        contentY = bottom - height
                }

                Column {
                    id: inputsColumn
                    width: inputsView.width

                    Repeater {
                        id: inputs
                        objectName: "setupInputs"
                        model: step.setup.meters

                        delegate: RowLayout {
                            id: inputRow
                            required property var model
                            required property int index
                            readonly property string name: step.setup.inputNames[index] || model.label
                            readonly property bool shown: step.filter === "" || name.toLowerCase().indexOf(step.filter) >= 0
                            visible: shown
                            height: shown ? 34 : 0
                            width: inputsColumn.width
                            spacing: 8

                            LevelMeter {
                                label: inputRow.name
                                valueText: inputRow.model.levelText
                                fraction: inputRow.model.fraction
                                clipped: inputRow.model.clipped
                                labelWidth: 84
                                barWidth: 50
                                Layout.preferredWidth: 186
                                Accessible.name: inputRow.model.accessibleText
                            }
                            RadioButton {
                                objectName: "setupMic" + inputRow.index
                                text: qsTr("Mic")
                                checked: step.setup.micChannel === inputRow.index
                                ButtonGroup.group: micGroup
                                onClicked: step.setup.micChannel = inputRow.index
                                onActiveFocusChanged: if (activeFocus) inputsView.reveal(inputRow)
                                Accessible.name: qsTr("%1 is the mic").arg(inputRow.name)
                            }
                            RadioButton {
                                objectName: "setupReference" + inputRow.index
                                visible: step.tune && !step.setup.internalReference
                                text: qsTr("Reference")
                                checked: step.setup.referenceChannel === inputRow.index
                                ButtonGroup.group: referenceGroup
                                onClicked: step.setup.referenceChannel = inputRow.index
                                onActiveFocusChanged: if (activeFocus) inputsView.reveal(inputRow)
                                Accessible.name: qsTr("%1 is the reference").arg(inputRow.name)
                            }
                            Item {
                                Layout.fillWidth: true
                            }
                        }
                    }
                }
            }

            Label {
                visible: step.tune
                text: qsTr("Test signal goes to")
                Layout.topMargin: 6
            }
            Flow {
                visible: step.tune
                spacing: 4
                Layout.fillWidth: true
                Repeater {
                    model: step.tune ? step.setup.outputNames : []
                    CheckBox {
                        required property int index
                        required property string modelData
                        text: modelData
                        checked: step.setup.outputs[index] === true
                        onToggled: {
                            const list = step.setup.outputs.slice()
                            list[index] = checked
                            step.setup.outputs = list
                        }
                    }
                }
            }
            CheckBox {
                visible: step.tune
                text: qsTr("No loopback cable (internal reference)")
                checked: step.setup.internalReference
                onToggled: step.setup.internalReference = checked
            }
            Label {
                visible: step.tune && step.setup.internalReference
                text: qsTr("Less accurate: doesn't include the interface's own delay. Use a cable when you can.")
                color: Theme.textSecondary
                wrapMode: Text.Wrap
                Layout.fillWidth: true
                Layout.leftMargin: 28
            }
        }
    }

    CalibrationFileDialog {
        id: calibrationDialog
        onAccepted: step.setup.setCalibrationFile(selectedFile)
    }
}
