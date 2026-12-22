// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import App.Charts
import App.Ui

// A frequency plot with its frame, grid, crosshair and pointer handling
// (DESIGN.md §5.2, §5.5): magnitude, phase, coherence, group delay or RTA.
// Plots of a stack share `axis`; each has its own value axis with the
// plot type's default range (OSM's).
PlotFrame {
    id: view

    property int type: FrequencyPlot.Magnitude
    property alias traces: plot.traces
    property alias plot: plot
    property alias valueAxis: valueAxisItem
    property FrequencyAxis axis
    property int pointsPerOctave: 12
    property int coherenceMode: FrequencyPlot.CoherenceNormal
    // below it, magnitude and phase fade; the coherence plot draws it
    property real coherenceThreshold: 0.7
    property bool rtaSpl: false
    // Compare's difference plot (DESIGN.md §8): its own title, and a
    // magnitude range centred on 0 dB, closer in
    property string customTitle: ""
    property bool centredRange: false
    // the trace whose line is under the pointer, within 6 px above or
    // below it, for the hover highlight (DESIGN.md §5.6); null while
    // dragging or away from every line
    property ChartTrace hoveredTrace: null

    frequencyAxis: axis
    yAxis: valueAxisItem

    title: {
        if (customTitle !== "")
            return customTitle
        switch (type) {
        case FrequencyPlot.Magnitude: return qsTr("Magnitude")
        case FrequencyPlot.Phase: return qsTr("Phase")
        case FrequencyPlot.Coherence: return qsTr("Coherence")
        case FrequencyPlot.GroupDelay: return qsTr("Group delay")
        case FrequencyPlot.Rta: return qsTr("RTA")
        }
        return ""
    }
    unit: valueAxisItem.unit

    // [default min, default max, lower limit, upper limit, unit, steps]
    readonly property var range: {
        switch (type) {
        case FrequencyPlot.Magnitude: return centredRange ? [-12, 12, -36, 36, "dB", []] : [-18, 18, -36, 36, "dB", []]
        case FrequencyPlot.Phase: return [-180, 180, -180, 180, "°", [15, 30, 45, 90, 180]]
        case FrequencyPlot.Coherence:
            return coherenceMode === FrequencyPlot.CoherenceSnr
                    ? [0, 50, -50, 50, "dB", []] : [0, 100, 0, 100, "%", []]
        case FrequencyPlot.GroupDelay: return [-1, 40, -50, 50, "ms", []]
        case FrequencyPlot.Rta:
            return rtaSpl ? [60, 100, 40, 142, "dB SPL", []] : [-140, 0, -140, 40, "dBFS", []]
        }
        return [0, 1, 0, 1, "", []]
    }
    onRangeChanged: valueAxisItem.reset()

    ValueAxis {
        id: valueAxisItem
        objectName: "valueAxis"
        defaultMin: view.range[0]
        defaultMax: view.range[1]
        lowerLimit: view.range[2]
        upperLimit: view.range[3]
        unit: view.range[4]
        steps: view.range[5]
        Component.onCompleted: reset()
    }

    PlotGrid {
        anchors.fill: parent
        frequencyAxis: view.axis
        yAxis: valueAxisItem
        ySpacing: view.ySpacing
        color: Theme.grid
        // the coherence threshold (§5.2): 70 % unless set, OSM's
        markers: view.type === FrequencyPlot.Coherence && view.coherenceMode !== FrequencyPlot.CoherenceSnr
                 ? [view.coherenceThreshold * 100] : []
        markerColor: Theme.textSecondary
    }

    FrequencyPlot {
        id: plot
        objectName: "frequencyPlot"
        anchors.fill: parent
        type: view.type
        axis: view.axis
        valueAxis: valueAxisItem
        pointsPerOctave: view.pointsPerOctave
        coherenceMode: view.coherenceMode
        coherenceThreshold: view.coherenceThreshold
        rtaSpl: view.rtaSpl
    }

    Crosshair {
        axis: view.axis
    }

    PlotPointer {
        id: pointer
        anchors.fill: parent
        frequencyAxis: view.axis
        yAxis: valueAxisItem
    }
    Connections {
        target: pointer
        function find() {
            view.hoveredTrace = pointer.containsMouse && !pointer.pressed
                    ? plot.traceNear(pointer.mouseX, pointer.mouseY, 6) : null
        }
        function onPositionChanged() { find() }
        function onContainsMouseChanged() { find() }
        function onPressedChanged() { find() }
    }
}
