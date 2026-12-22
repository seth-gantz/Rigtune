// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Charts
import App.ViewModels
import App.Ui

// A plot's [⋯] settings (DESIGN.md §5.2): the options that apply to its
// type. They stay while the layout does; saving them with the layout comes
// with layout presets in Phase 4 (D57).
AppPopup {
    id: plotSettings
    accessibleName: qsTr("Plot settings")

    required property PlotSlot slot

    readonly property int type: slot.frequencyType
    readonly property int timeType: slot.timeType

    width: 300
    padding: 14
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.grid
        radius: 6
    }

    contentItem: ColumnLayout {
        spacing: 6

        Heading {
            text: qsTr("Plot settings")
        }

        CheckBox {
            visible: plotSettings.type === FrequencyPlot.Magnitude || plotSettings.type === FrequencyPlot.Phase
                     || plotSettings.type === FrequencyPlot.GroupDelay
            text: qsTr("Fade low-coherence data")
            checked: plotSettings.slot.coherenceFade
            onToggled: plotSettings.slot.coherenceFade = checked
        }
        CheckBox {
            visible: plotSettings.type === FrequencyPlot.Magnitude
            text: qsTr("Linear magnitude")
            checked: plotSettings.slot.magnitudeLinear
            onToggled: plotSettings.slot.magnitudeLinear = checked
        }
        CheckBox {
            visible: plotSettings.type === FrequencyPlot.Magnitude
            text: qsTr("Invert")
            checked: plotSettings.slot.invert
            onToggled: plotSettings.slot.invert = checked
        }
        RowLayout {
            visible: plotSettings.type === FrequencyPlot.Phase
            Label {
                text: qsTr("Range")
            }
            ComboBox {
                model: [qsTr("±180°"), qsTr("0 to 360°")]
                currentIndex: plotSettings.slot.phasePositive ? 1 : 0
                onActivated: (index) => plotSettings.slot.phasePositive = index === 1
                Layout.fillWidth: true
                Accessible.name: qsTr("Phase range")
            }
        }
        RowLayout {
            visible: plotSettings.type === FrequencyPlot.Phase
            Label {
                text: qsTr("Rotation")
            }
            SpinBox {
                objectName: "phaseRotation"
                from: -180
                to: 180
                stepSize: 15
                editable: true
                wrap: true
                value: Math.round(plotSettings.slot.phaseRotation)
                onValueModified: plotSettings.slot.phaseRotation = value
                textFromValue: (value) => value + "°"
                valueFromText: (text) => parseInt(text)
                Layout.fillWidth: true
                Accessible.name: qsTr("Phase rotation, degrees")
            }
        }
        RowLayout {
            visible: plotSettings.type === FrequencyPlot.Coherence
            Label {
                text: qsTr("Show as")
            }
            ComboBox {
                model: [qsTr("Coherence"), qsTr("Coherence squared"), qsTr("Signal-to-noise")]
                currentIndex: plotSettings.slot.coherenceMode
                onActivated: (index) => plotSettings.slot.coherenceMode = index
                Layout.fillWidth: true
                Accessible.name: qsTr("Coherence shown as")
            }
        }
        RowLayout {
            // where magnitude and phase fade, and the coherence plot's line
            visible: (plotSettings.type === FrequencyPlot.Magnitude || plotSettings.type === FrequencyPlot.Phase)
                     && plotSettings.slot.coherenceFade
                     || plotSettings.type === FrequencyPlot.Coherence
                        && plotSettings.slot.coherenceMode !== FrequencyPlot.CoherenceSnr
            Label {
                text: qsTr("Threshold")
            }
            SpinBox {
                objectName: "coherenceThreshold"
                from: 0
                to: 100
                stepSize: 5
                editable: true
                value: Math.round(plotSettings.slot.coherenceThreshold * 100)
                onValueModified: plotSettings.slot.coherenceThreshold = value / 100
                textFromValue: (value) => value + " %"
                valueFromText: (text) => parseInt(text)
                Layout.fillWidth: true
                Accessible.name: qsTr("Coherence threshold, percent")
            }
        }
        RowLayout {
            visible: plotSettings.type === FrequencyPlot.Rta
            Label {
                text: qsTr("Style")
            }
            ComboBox {
                model: [qsTr("Line"), qsTr("Bars")]
                currentIndex: plotSettings.slot.rtaStyle
                onActivated: (index) => plotSettings.slot.rtaStyle = index
                Layout.fillWidth: true
                Accessible.name: qsTr("RTA style")
            }
        }
        RowLayout {
            visible: plotSettings.type === FrequencyPlot.Rta
            Label {
                text: qsTr("Scale")
            }
            ComboBox {
                model: [qsTr("dBFS"), qsTr("dB SPL")]
                currentIndex: plotSettings.slot.rtaSpl ? 1 : 0
                onActivated: (index) => plotSettings.slot.rtaSpl = index === 1
                Layout.fillWidth: true
                Accessible.name: qsTr("RTA scale")
            }
        }
        CheckBox {
            visible: plotSettings.type === FrequencyPlot.Rta
            text: qsTr("Peak hold")
            checked: plotSettings.slot.showPeaks
            onToggled: plotSettings.slot.showPeaks = checked
        }
        RowLayout {
            visible: plotSettings.timeType === TimePlot.Impulse
            Label {
                text: qsTr("Y scale")
            }
            ComboBox {
                model: [qsTr("Linear"), qsTr("Log (dB)")]
                currentIndex: plotSettings.slot.impulseLog ? 1 : 0
                onActivated: (index) => plotSettings.slot.impulseLog = index === 1
                Layout.fillWidth: true
                Accessible.name: qsTr("Impulse Y scale")
            }
        }
        CheckBox {
            visible: plotSettings.timeType === TimePlot.Impulse || plotSettings.timeType === TimePlot.Step
            text: qsTr("Normalise")
            checked: plotSettings.slot.normalize
            onToggled: plotSettings.slot.normalize = checked
        }
        // the spectrogram's colours: the levels at the bottom and top of
        // the colour bar (§9.5); a change starts its history again
        RowLayout {
            visible: plotSettings.slot.spectrogram
            Label {
                text: qsTr("Colours")
            }
            SpinBox {
                objectName: "spectrogramMin"
                from: plotSettings.slot.spectrogramFloor
                to: plotSettings.slot.spectrogramMaxDb - plotSettings.slot.spectrogramSpan
                stepSize: 5
                editable: true
                value: plotSettings.slot.spectrogramMinDb
                onValueModified: plotSettings.slot.spectrogramMinDb = value
                textFromValue: (value) => value + " dB"
                valueFromText: (text) => parseInt(text)
                Layout.fillWidth: true
                Accessible.name: qsTr("Spectrogram colours from, dB")
            }
            Label {
                text: qsTr("to")
            }
            SpinBox {
                objectName: "spectrogramMax"
                from: plotSettings.slot.spectrogramMinDb + plotSettings.slot.spectrogramSpan
                to: plotSettings.slot.spectrogramCeiling
                stepSize: 5
                editable: true
                value: plotSettings.slot.spectrogramMaxDb
                onValueModified: plotSettings.slot.spectrogramMaxDb = value
                textFromValue: (value) => value + " dB"
                valueFromText: (text) => parseInt(text)
                Layout.fillWidth: true
                Accessible.name: qsTr("Spectrogram colours to, dB")
            }
        }
        CheckBox {
            objectName: "spectrogramPause"
            visible: plotSettings.slot.spectrogram
            text: qsTr("Pause")
            checked: plotSettings.slot.spectrogramPaused
            onToggled: plotSettings.slot.spectrogramPaused = checked
        }
        // level over time: the SPL strip's metrics, RMS or peak (§7)
        RowLayout {
            visible: plotSettings.timeType === TimePlot.Level
            Label {
                text: qsTr("Level")
            }
            ComboBox {
                objectName: "levelMetric"
                // [curve, time]
                readonly property var choices: [[TimePlot.CurveA, TimePlot.Slow], [TimePlot.CurveA, TimePlot.Fast],
                                                [TimePlot.CurveC, TimePlot.Slow], [TimePlot.CurveC, TimePlot.Fast],
                                                [TimePlot.CurveZ, TimePlot.Slow], [TimePlot.CurveZ, TimePlot.Fast]]
                model: [qsTr("A, Slow"), qsTr("A, Fast"), qsTr("C, Slow"), qsTr("C, Fast"), qsTr("Z, Slow"),
                        qsTr("Z, Fast")]
                currentIndex: choices.findIndex((c) => c[0] === plotSettings.slot.levelCurve
                                                       && c[1] === plotSettings.slot.levelTime)
                onActivated: (index) => {
                    plotSettings.slot.levelCurve = choices[index][0]
                    plotSettings.slot.levelTime = choices[index][1]
                }
                Layout.fillWidth: true
                Accessible.name: qsTr("Weighting and time")
            }
        }
        RowLayout {
            visible: plotSettings.timeType === TimePlot.Level
            Label {
                text: qsTr("Show as")
            }
            ComboBox {
                model: [qsTr("RMS"), qsTr("Peak")]
                currentIndex: plotSettings.slot.levelPeak ? 1 : 0
                onActivated: (index) => plotSettings.slot.levelPeak = index === 1
                Layout.fillWidth: true
                Accessible.name: qsTr("Level shown as")
            }
        }
        CheckBox {
            objectName: "levelPause"
            visible: plotSettings.timeType === TimePlot.Level
            text: qsTr("Pause")
            checked: plotSettings.slot.levelPaused
            onToggled: plotSettings.slot.levelPaused = checked
        }
        CheckBox {
            visible: plotSettings.type >= 0
            text: qsTr("Show values table")
            checked: plotSettings.slot.valuesTable
            onToggled: plotSettings.slot.valuesTable = checked
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: qsTr("The plot's values at the 1/3-octave centres, so they can be read without telling colours apart.")
        }
        RowLayout {
            visible: plotSettings.type >= 0 || plotSettings.timeType >= 0
            Button {
                objectName: "setRange"
                text: qsTr("Set range…")
                flat: true
                onClicked: {
                    plotSettings.close()
                    plotSettings.slot.openRangeDialog()
                }
            }
            Button {
                text: qsTr("Reset view")
                flat: true
                onClicked: {
                    plotSettings.slot.resetView()
                    plotSettings.close()
                }
            }
        }
    }
}
