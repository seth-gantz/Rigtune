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
    property alias timeAxis: timeAxisItem
    property alias valueAxis: valueAxisItem
    property bool impulseLog: false
    // Level over time: dB SPL once calibrated, else dBFS (D68)
    property bool levelSpl: true
    // [min, max] in place of the type's default time range; Reset view
    // returns to it (Setup step ④)
    property var timeRange: []

    xAxis: timeAxisItem
    yAxis: valueAxisItem
    xUnit: timeAxisItem.unit

    // a caller's title replaces the type's
    property string customTitle: ""
    title: {
        if (customTitle.length > 0)
            return customTitle
        switch (type) {
        case TimePlot.Impulse: return qsTr("Impulse response")
        case TimePlot.Step: return qsTr("Step response")
        case TimePlot.Level: return qsTr("Level over time")
        }
        return ""
    }
    unit: valueAxisItem.unit

    // [time default min, max, lower, upper, unit; value default min, max, lower, upper, unit]
    readonly property var range: {
        switch (type) {
        case TimePlot.Impulse:
            return impulseLog ? [-100, 900, -2000, 20000, "ms", -100, 0, -140, 40, "dB"]
                              : [-5, 5, -500, 500, "ms", -1, 1, -2, 2, ""]
        case TimePlot.Step: return [-5, 5, -500, 500, "ms", -1, 1, -2, 2, ""]
        case TimePlot.Level:
            return levelSpl ? [-60, 0, -600, 0, "s", 62, 140, 20, 140, "dB SPL"]
                            : [-60, 0, -600, 0, "s", -78, 0, -120, 0, "dBFS"]
        }
        return [0, 1, 0, 1, "", 0, 1, 0, 1, ""]
    }
    // once the axes' bindings have the new range
    onRangeChanged: Qt.callLater(() => {
        timeAxisItem.reset()
        valueAxisItem.reset()
    })

    ValueAxis {
        id: timeAxisItem
        vertical: false
        defaultMin: view.timeRange.length === 2 ? view.timeRange[0] : view.range[0]
        defaultMax: view.timeRange.length === 2 ? view.timeRange[1] : view.range[1]
        lowerLimit: view.range[2]
        upperLimit: view.range[3]
        unit: view.range[4]
        Component.onCompleted: reset()
    }
    ValueAxis {
        id: valueAxisItem
        defaultMin: view.range[5]
        defaultMax: view.range[6]
        lowerLimit: view.range[7]
        upperLimit: view.range[8]
        unit: view.range[9]
        Component.onCompleted: reset()
    }

    PlotGrid {
        anchors.fill: parent
        xAxis: timeAxisItem
        yAxis: valueAxisItem
        xSpacing: view.xSpacing
        ySpacing: view.ySpacing
        color: Theme.grid
    }

    TimePlot {
        id: plot
        objectName: "timePlot"
        anchors.fill: parent
        type: view.type
        timeAxis: timeAxisItem
        valueAxis: valueAxisItem
        impulseLog: view.impulseLog
        levelSpl: view.levelSpl
    }

    PlotPointer {
        anchors.fill: parent
        xAxis: timeAxisItem
        yAxis: valueAxisItem
    }
}
