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
            }
        }
        CheckBox {
            visible: plotSettings.timeType === TimePlot.Impulse || plotSettings.timeType === TimePlot.Step
            text: qsTr("Normalise")
            checked: plotSettings.slot.normalize
            onToggled: plotSettings.slot.normalize = checked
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
