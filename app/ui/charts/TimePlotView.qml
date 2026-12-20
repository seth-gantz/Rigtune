// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import App.Charts
import App.Ui

// Impulse, step response or level over time, with its frame and grid
// (DESIGN.md §5.2). Each has its own time axis (OSM's default ranges).
PlotFrame {
    id: view

    property int type: TimePlot.Impulse
    property alias traces: plot.traces
    property alias plot: plot
    property alias timeAxis: timeAxis
    property alias valueAxis: valueAxis
    property bool impulseLog: false

    xAxis: timeAxis
    yAxis: valueAxis
    xUnit: timeAxis.unit

    title: {
        switch (type) {
        case TimePlot.Impulse: return qsTr("Impulse response")
        case TimePlot.Step: return qsTr("Step response")
        case TimePlot.Level: return qsTr("Level over time")
        }
        return ""
    }
    unit: valueAxis.unit

    // [time default min, max, lower, upper, unit; value default min, max, lower, upper, unit]
    readonly property var range: {
        switch (type) {
        case TimePlot.Impulse:
            return impulseLog ? [-100, 900, -2000, 20000, "ms", -100, 0, -140, 40, "dB"]
                              : [-5, 5, -500, 500, "ms", -1, 1, -2, 2, ""]
        case TimePlot.Step: return [-5, 5, -500, 500, "ms", -1, 1, -2, 2, ""]
        case TimePlot.Level: return [-60, 0, -600, 0, "s", 62, 140, 20, 140, "dB"]
        }
        return [0, 1, 0, 1, "", 0, 1, 0, 1, ""]
    }
    onRangeChanged: {
        timeAxis.reset()
        valueAxis.reset()
    }

    ValueAxis {
        id: timeAxis
        vertical: false
        defaultMin: view.range[0]
        defaultMax: view.range[1]
        lowerLimit: view.range[2]
        upperLimit: view.range[3]
        unit: view.range[4]
        Component.onCompleted: reset()
    }
    ValueAxis {
        id: valueAxis
        defaultMin: view.range[5]
        defaultMax: view.range[6]
        lowerLimit: view.range[7]
        upperLimit: view.range[8]
        unit: view.range[9]
        Component.onCompleted: reset()
    }

    Grid {
        anchors.fill: parent
        xAxis: timeAxis
        yAxis: valueAxis
        xSpacing: view.xSpacing
        ySpacing: view.ySpacing
        color: Theme.grid
    }

    TimePlot {
        id: plot
        anchors.fill: parent
        type: view.type
        timeAxis: timeAxis
        valueAxis: valueAxis
        impulseLog: view.impulseLog
    }

    PlotPointer {
        anchors.fill: parent
        xAxis: timeAxis
        yAxis: valueAxis
    }
}
