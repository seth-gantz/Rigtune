// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import App.Charts
import App.Ui

// The spectrogram of one trace (DESIGN.md §5.2, §9.5), newest at the top,
// with a colour bar and its dB labels at the right edge.
PlotFrame {
    id: view

    property alias trace: spectrogramItem.trace
    property alias spectrogram: spectrogramItem
    property FrequencyAxis axis
    property int pointsPerOctave: 12

    frequencyAxis: axis
    yAxis: timeAxis
    rightMargin: 64
    title: spectrogramItem.paused ? qsTr("Spectrogram, paused") : qsTr("Spectrogram")
    unit: spectrogramItem.trace ? spectrogramItem.trace.name : ""

    readonly property real history: spectrogramItem.rows * spectrogramItem.rowInterval

    // seconds before now, newest at the top
    ValueAxis {
        id: timeAxis
        defaultMin: -view.history
        defaultMax: 0
        lowerLimit: -view.history
        upperLimit: 0
        unit: "s"
        Component.onCompleted: reset()
    }
    ValueAxis {
        id: levelAxis
        lowerLimit: -200
        upperLimit: 200
        defaultMin: spectrogramItem.minDb
        defaultMax: spectrogramItem.maxDb
        onDefaultMinChanged: reset()
        onDefaultMaxChanged: reset()
        Component.onCompleted: reset()
    }

    Spectrogram {
        id: spectrogramItem
        objectName: "spectrogram"
        anchors.fill: parent
        axis: view.axis
        pointsPerOctave: view.pointsPerOctave
    }

    PlotGrid {
        anchors.fill: parent
        frequencyAxis: view.axis
        color: Qt.rgba(1, 1, 1, 0.12)
    }

    Crosshair {
        axis: view.axis
    }

    PlotPointer {
        anchors.fill: parent
        frequencyAxis: view.axis
    }

    ColorBar {
        id: bar
        x: view.plotArea.width + 12
        width: 12
        height: view.plotArea.height
    }

    Repeater {
        model: levelAxis.labels(levelAxis.min, levelAxis.max, view.plotArea.height, view.ySpacing)
        Text {
            required property real modelData
            x: bar.x + bar.width + 4
            y: levelAxis.toPosition(modelData, view.plotArea.height) - height / 2
            text: levelAxis.label(modelData)
            color: Theme.textSecondary
            font.pixelSize: Theme.axisLabelSize
            font.features: { "tnum": 1 }
        }
    }
}
