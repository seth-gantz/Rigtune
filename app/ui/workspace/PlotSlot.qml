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
    property real phaseRotation: 0          // degrees
    property real coherenceThreshold: 0.7   // OSM's
    property bool magnitudeLinear: false
    property bool invert: false
    property int rtaStyle: FrequencyPlot.RtaLine
    property bool rtaSpl: false
    property bool showPeaks: false
    property bool impulseLog: false
    property bool normalize: false
    property bool valuesTable: false
    // spectrogram: OSM's dB range; level over time: the SPL strip's metric
    property real spectrogramMinDb: -90
    property real spectrogramMaxDb: 10
    property bool spectrogramPaused: false
    readonly property int spectrogramFloor: -150   // the settings' limits, and
    readonly property int spectrogramCeiling: 20   // at least 10 dB between
    readonly property int spectrogramSpan: 10
    property int levelCurve: TimePlot.CurveA
    property int levelTime: TimePlot.Slow
    property bool levelPeak: false
    property bool levelPaused: false
    readonly property bool spectrogram: plotType === LayoutViewModel.SpectrogramPlot
    // the plot's frame, for "Set range…": its axes and units
    readonly property PlotFrame frame: loader.item as PlotFrame

    readonly property int frequencyType: {
        switch (plotType) {
        case LayoutViewModel.Magnitude:
        case LayoutViewModel.CompareDifference: return FrequencyPlot.Magnitude
        case LayoutViewModel.Phase:
        case LayoutViewModel.CompareDifferencePhase: return FrequencyPlot.Phase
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
                                       || plotType === LayoutViewModel.CompareDifferencePhase
    readonly property bool splPanel: plotType === LayoutViewModel.SplPanel
    readonly property var plotTraces: difference ? app.compare.differenceTraces
                                    : needsReference ? traces.transferTraces : traces.chartTraces
    // The trace under this plot's pointer dims the others, as hovering its
    // row does (§5.6). Leaving it clears only a highlight this plot set,
    // followed by its trace, since rows move. A difference trace has no row.
    property ChartTrace hoveredTrace: null
    onHoveredTraceChanged: {
        const row = traces.rowOfChart(hoveredTrace)
        if (row >= 0)
            traces.hoveredIndex = row
        else if (lastHovered && traces.hoveredIndex === traces.rowOfChart(lastHovered))
            traces.hoveredIndex = -1
        lastHovered = row >= 0 ? hoveredTrace : null
    }
    property ChartTrace lastHovered: null

    // "Level over time (LA Slow)", as the SPL panel's strip; ", paused"
    readonly property string levelTitle: {
        const curve = ["A", "C", "Z"][levelCurve] || "A"
        const fast = levelTime === TimePlot.Fast
        const metric = (levelPeak ? (fast ? qsTr("L%1peak Fast") : qsTr("L%1peak Slow"))
                                  : (fast ? qsTr("L%1 Fast") : qsTr("L%1 Slow"))).arg(curve)
        return levelPaused ? qsTr("Level over time (%1), paused").arg(metric)
                           : qsTr("Level over time (%1)").arg(metric)
    }

    function openRangeDialog() {
        rangeDialog.open()
    }
    RangeDialog {
        id: rangeDialog
        objectName: "rangeDialog"
        frame: plotSlot.frame
    }

    function resetView() {
        if (loader.item && loader.item.valueAxis)
            loader.item.valueAxis.reset()
        if (loader.item && loader.item.timeAxis)
            loader.item.timeAxis.reset()
    }

    // For layout presets (§13): the settings above, the axis ranges and
    // the SPL panel's level strip.
    function viewState() {
        const state = {
            type: plotType,
            coherenceFade: coherenceFade,
            coherenceMode: coherenceMode,
            phasePositive: phasePositive,
            phaseRotation: phaseRotation,
            coherenceThreshold: coherenceThreshold,
            magnitudeLinear: magnitudeLinear,
            invert: invert,
            rtaStyle: rtaStyle,
            rtaSpl: rtaSpl,
            showPeaks: showPeaks,
            impulseLog: impulseLog,
            normalize: normalize,
            valuesTable: valuesTable,
            spectrogramMinDb: spectrogramMinDb,
            spectrogramMaxDb: spectrogramMaxDb,
            levelCurve: levelCurve,
            levelTime: levelTime,
            levelPeak: levelPeak
        }
        const frequencyView = loader.item as FrequencyPlotView
        const timeView = loader.item as TimePlotView
        const panel = loader.item as SplPanel
        if (frequencyView)
            state.value = [frequencyView.valueAxis.min, frequencyView.valueAxis.max]
        if (timeView) {
            state.value = [timeView.valueAxis.min, timeView.valueAxis.max]
            state.time = [timeView.timeAxis.min, timeView.timeAxis.max]
        }
        if (panel) {
            state.stripMinutes = panel.stripMinutes
            state.stripCurve = panel.stripCurve
            state.stripTime = panel.stripTime
        }
        return state
    }
    // A preset's values are checked here: anything else keeps its setting.
    function applyViewState(state) {
        if (!state || state.type !== plotType)
            return
        const flag = (value, fallback) => typeof value === "boolean" ? value : fallback
        const choice = (value, choices, fallback) => choices.indexOf(value) >= 0 ? value : fallback
        const within = (value, low, high, fallback) => typeof value === "number" && value >= low && value <= high
                                                       ? value : fallback
        coherenceFade = flag(state.coherenceFade, coherenceFade)
        coherenceMode = choice(state.coherenceMode, [FrequencyPlot.CoherenceNormal, FrequencyPlot.CoherenceSquared,
                                                     FrequencyPlot.CoherenceSnr], coherenceMode)
        phasePositive = flag(state.phasePositive, phasePositive)
        phaseRotation = within(state.phaseRotation, -180, 180, phaseRotation)
        coherenceThreshold = within(state.coherenceThreshold, 0, 1, coherenceThreshold)
        magnitudeLinear = flag(state.magnitudeLinear, magnitudeLinear)
        invert = flag(state.invert, invert)
        rtaStyle = choice(state.rtaStyle, [FrequencyPlot.RtaLine, FrequencyPlot.RtaBars], rtaStyle)
        rtaSpl = flag(state.rtaSpl, rtaSpl)
        showPeaks = flag(state.showPeaks, showPeaks)
        impulseLog = flag(state.impulseLog, impulseLog)
        normalize = flag(state.normalize, normalize)
        valuesTable = flag(state.valuesTable, valuesTable)
        const maxDb = within(state.spectrogramMaxDb, spectrogramFloor + spectrogramSpan, spectrogramCeiling,
                             spectrogramMaxDb)
        spectrogramMinDb = within(state.spectrogramMinDb, spectrogramFloor, maxDb - spectrogramSpan, spectrogramMinDb)
        spectrogramMaxDb = maxDb
        levelCurve = choice(state.levelCurve, [TimePlot.CurveA, TimePlot.CurveC, TimePlot.CurveZ], levelCurve)
        levelTime = choice(state.levelTime, [TimePlot.Fast, TimePlot.Slow], levelTime)
        levelPeak = flag(state.levelPeak, levelPeak)
        const panel = loader.item as SplPanel
        if (panel) {
            panel.stripMinutes = choice(state.stripMinutes, panel.minuteChoices, panel.stripMinutes)
            panel.stripCurve = choice(state.stripCurve, [TimePlot.CurveA, TimePlot.CurveC, TimePlot.CurveZ],
                                      panel.stripCurve)
            panel.stripTime = choice(state.stripTime, [TimePlot.Fast, TimePlot.Slow], panel.stripTime)
        }
        // after the settings' new axis limits, and TimePlotView's own reset
        // one event later
        Qt.callLater(plotSlot.restoreRangesLater, state)
    }
    function restoreRangesLater(state) {
        Qt.callLater(plotSlot.restoreRanges, state)
    }
    function restoreRanges(state) {
        const frequencyView = loader.item as FrequencyPlotView
        const timeView = loader.item as TimePlotView
        // sequences from C++, not JS arrays
        const value = state.value ? Array.from(state.value) : []
        const time = state.time ? Array.from(state.time) : []
        if (frequencyView && value.length === 2)
            frequencyView.valueAxis.setRange(Number(value[0]), Number(value[1]))
        if (timeView && value.length === 2)
            timeView.valueAxis.setRange(Number(value[0]), Number(value[1]))
        if (timeView && time.length === 2)
            timeView.timeAxis.setRange(Number(time[0]), Number(time[1]))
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
            customTitle: plotSlot.plotType === LayoutViewModel.CompareDifferencePhase
                         ? qsTr("Phase difference A \u2212 B")
                         : plotSlot.difference ? plotSlot.app.compare.differenceTitle : ""
            centredRange: plotSlot.plotType === LayoutViewModel.CompareDifference
            traces: plotSlot.plotTraces
            axis: plotSlot.axis
            xLabels: plotSlot.xLabels
            pointsPerOctave: plotSlot.app.layout.pointsPerOctave
            coherenceMode: plotSlot.coherenceMode
            coherenceThreshold: plotSlot.coherenceThreshold
            rtaSpl: plotSlot.rtaSpl
            plot.coherenceFade: plotSlot.coherenceFade
            plot.phasePositive: plotSlot.phasePositive
            plot.phaseRotation: plotSlot.phaseRotation
            plot.magnitudeLinear: plotSlot.magnitudeLinear
            plot.invert: plotSlot.invert
            plot.rtaStyle: plotSlot.rtaStyle
            plot.showPeaks: plotSlot.showPeaks
            onHoveredTraceChanged: plotSlot.hoveredTrace = hoveredTrace
            Component.onDestruction: plotSlot.hoveredTrace = null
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
            plot.levelCurve: plotSlot.levelCurve
            plot.levelTime: plotSlot.levelTime
            plot.levelPeak: plotSlot.levelPeak
            plot.levelPaused: plotSlot.levelPaused
            customTitle: plotSlot.timeType === TimePlot.Level ? plotSlot.levelTitle : ""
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
            spectrogram.minDb: plotSlot.spectrogramMinDb
            spectrogram.maxDb: plotSlot.spectrogramMaxDb
            spectrogram.paused: plotSlot.spectrogramPaused
        }
    }

    // [⋯] in the header, right of the plot's name
    IconButton {
        id: settingsButton
        objectName: "plotSettingsButton"
        x: 52 + titleMetrics.advanceWidth + 8
        y: -2
        implicitWidth: 26
        implicitHeight: 26
        iconName: "ellipsis"
        tip: qsTr("Plot settings")
        // the SPL panel has its own [⋯] (§7)
        visible: !plotSlot.splPanel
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
            objectName: "plotSettings"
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
