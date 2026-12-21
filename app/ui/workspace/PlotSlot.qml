// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Charts
import App.ViewModels
import App.Ui

// One plot of the stack (DESIGN.md §5.2): the plot view for its type, the
// [⋯] settings button in its header, and the message a plot shows when it
// has nothing to draw for the current traces.
Item {
    id: plotSlot

    required property AppViewModel app
    required property int plotType
    required property FrequencyAxis axis
    property bool xLabels: true
    readonly property TracesViewModel traces: app.traces

    // the plot's settings (§5.2), kept while the layout stays (D57)
    property bool coherenceFade: true
    property int coherenceMode: FrequencyPlot.CoherenceNormal
    property bool phasePositive: false
    property bool magnitudeLinear: false
    property bool invert: false
    property int rtaStyle: FrequencyPlot.RtaLine
    property bool rtaSpl: false
    property bool showPeaks: false
    property bool impulseLog: false
    property bool normalize: false
    property bool valuesTable: false

    readonly property int frequencyType: {
        switch (plotType) {
        case LayoutViewModel.Magnitude:
        case LayoutViewModel.CompareDifference: return FrequencyPlot.Magnitude
        case LayoutViewModel.Phase: return FrequencyPlot.Phase
        case LayoutViewModel.Coherence: return FrequencyPlot.Coherence
        case LayoutViewModel.GroupDelay: return FrequencyPlot.GroupDelay
        case LayoutViewModel.Rta: return FrequencyPlot.Rta
        }
        return -1
    }
    readonly property int timeType: {
        switch (plotType) {
        case LayoutViewModel.ImpulseResponse: return TimePlot.Impulse
        case LayoutViewModel.StepResponse: return TimePlot.Step
        case LayoutViewModel.LevelOverTime: return TimePlot.Level
        }
        return -1
    }
    readonly property bool needsReference: frequencyType >= 0 ? frequencyType !== FrequencyPlot.Rta
                                                              : timeType === TimePlot.Impulse || timeType === TimePlot.Step
    readonly property bool difference: plotType === LayoutViewModel.CompareDifference
    readonly property bool splPanel: plotType === LayoutViewModel.SplPanel
    readonly property var plotTraces: difference ? app.compare.differenceTraces
                                    : needsReference ? traces.transferTraces : traces.chartTraces

    function resetView() {
        if (loader.item && loader.item.valueAxis)
            loader.item.valueAxis.reset()
        if (loader.item && loader.item.timeAxis)
            loader.item.timeAxis.reset()
    }

    Loader {
        id: loader
        anchors.fill: parent
        sourceComponent: plotSlot.frequencyType >= 0 ? frequencyComponent
                       : plotSlot.timeType >= 0 ? timeComponent
                       : plotSlot.splPanel ? splComponent : spectrogramComponent
    }

    Component {
        id: frequencyComponent
        FrequencyPlotView {
            type: plotSlot.frequencyType
            customTitle: plotSlot.difference ? plotSlot.app.compare.differenceTitle : ""
            centredRange: plotSlot.difference
            traces: plotSlot.plotTraces
            axis: plotSlot.axis
            xLabels: plotSlot.xLabels
            pointsPerOctave: plotSlot.app.layout.pointsPerOctave
            coherenceMode: plotSlot.coherenceMode
            rtaSpl: plotSlot.rtaSpl
            plot.coherenceFade: plotSlot.coherenceFade
            plot.phasePositive: plotSlot.phasePositive
            plot.magnitudeLinear: plotSlot.magnitudeLinear
            plot.invert: plotSlot.invert
            plot.rtaStyle: plotSlot.rtaStyle
            plot.showPeaks: plotSlot.showPeaks
        }
    }
    Component {
        id: timeComponent
        TimePlotView {
            type: plotSlot.timeType
            traces: plotSlot.plotTraces
            impulseLog: plotSlot.impulseLog
            levelSpl: plotSlot.app.spl.calibrated
            plot.normalize: plotSlot.normalize
        }
    }
    Component {
        id: splComponent
        SplPanel {
            app: plotSlot.app
        }
    }
    Component {
        id: spectrogramComponent
        SpectrogramView {
            trace: plotSlot.traces.spectrogramTrace
            axis: plotSlot.axis
            pointsPerOctave: plotSlot.app.layout.pointsPerOctave
        }
    }

    // [⋯] in the header, right of the plot's name
    IconButton {
        id: settingsButton
        x: 52 + titleMetrics.advanceWidth + 8
        y: -2
        implicitWidth: 26
        implicitHeight: 26
        iconName: "ellipsis"
        tip: qsTr("Plot settings")
        // the SPL panel has its own [⋯] (§7)
        visible: plotSlot.plotType !== LayoutViewModel.SpectrogramPlot && !plotSlot.splPanel
        onClicked: settings.open()
        Accessible.name: qsTr("Settings of this plot")
        TextMetrics {
            id: titleMetrics
            font.pixelSize: Theme.headingSize
            font.weight: Font.DemiBold
            text: loader.item ? loader.item.title + (loader.item.unit ? "  ·  " + loader.item.unit : "") : ""
        }
        PlotSettings {
            id: settings
            slot: plotSlot
            y: settingsButton.height
        }
    }

    // what the plot needs, said inside the plot (§5.2, §5.9)
    Label {
        anchors.centerIn: parent
        width: Math.min(parent.width - 80, 420)
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Theme.textSecondary
        visible: text !== ""
        text: {
            if (plotSlot.plotType === LayoutViewModel.SpectrogramPlot)
                return plotSlot.traces.spectrogramTrace ? "" : qsTr("Select a live measurement in Traces to see its spectrogram.")
            if (plotSlot.difference)
                return ""
            if (plotSlot.needsReference && plotSlot.traces.transferTraces.length === 0 && plotSlot.traces.chartTraces.length > 0) {
                const name = loader.item ? loader.item.title : ""
                return qsTr("%1 needs a reference input. Set one in the Inspector.").arg(name)
            }
            return ""
        }
    }

    // "Show values table" (§5.2, §17.4)
    ValuesTable {
        visible: plotSlot.valuesTable && plotSlot.frequencyType >= 0
        active: visible
        traces: plotSlot.plotTraces
        type: plotSlot.frequencyType >= 0 ? plotSlot.frequencyType : 0
        pointsPerOctave: plotSlot.app.layout.pointsPerOctave
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.topMargin: 24
        anchors.bottomMargin: 8
        anchors.rightMargin: 12
        width: Math.min(parent.width / 2, 120 + 90 * plotSlot.plotTraces.length)
        onCloseRequested: plotSlot.valuesTable = false
    }
}
