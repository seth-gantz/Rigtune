// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import App.Charts
import App.Ui

// The Transfer function layout's plot stack (DESIGN.md §5.2): magnitude
// 45 %, phase 35 %, coherence 20 %, sharing one frequency axis; only the
// bottom plot labels it.
Column {
    id: stack

    property var traces: []
    property FrequencyAxis axis
    property int pointsPerOctave: 12
    readonly property real gap: 2

    spacing: gap

    FrequencyPlotView {
        width: stack.width
        height: (stack.height - 2 * stack.gap) * 0.45
        type: FrequencyPlot.Magnitude
        traces: stack.traces
        axis: stack.axis
        pointsPerOctave: stack.pointsPerOctave
        xLabels: false
    }
    FrequencyPlotView {
        width: stack.width
        height: (stack.height - 2 * stack.gap) * 0.35
        type: FrequencyPlot.Phase
        traces: stack.traces
        axis: stack.axis
        pointsPerOctave: stack.pointsPerOctave
        xLabels: false
    }
    FrequencyPlotView {
        width: stack.width
        height: (stack.height - 2 * stack.gap) * 0.20
        type: FrequencyPlot.Coherence
        traces: stack.traces
        axis: stack.axis
        pointsPerOctave: stack.pointsPerOctave
    }
}
