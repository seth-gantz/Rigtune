// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import App.Charts
import App.Ui

// The frame of one plot (DESIGN.md §5.2): the chart surface, the plot's
// name and unit, Y labels on the left and, on the bottom plot of a stack,
// X labels. Children go into `plotArea`, which the grid and the plot items
// fill.
Rectangle {
    id: frame

    property string title
    property string unit
    property ValueAxis yAxis
    property FrequencyAxis frequencyAxis
    property ValueAxis xAxis
    property string xUnit
    property bool xLabels: true
    property int rightMargin: 12
    default property alias content: plotAreaItem.data
    readonly property alias plotArea: plotAreaItem

    readonly property int leftMargin: 52
    readonly property int topMargin: 24
    readonly property int bottomMargin: xLabels ? 24 : 8
    readonly property real ySpacing: 28
    readonly property real frequencySpacing: 44
    readonly property real xSpacing: 60

    color: Theme.chartSurface

    // positions in pure JavaScript, so that bindings follow the axis ranges
    function yPosition(value) {
        return (yAxis.max - value) / (yAxis.max - yAxis.min) * plotAreaItem.height
    }
    function frequencyPosition(frequency) {
        return Math.log(frequency / frequencyAxis.min) / Math.log(frequencyAxis.max / frequencyAxis.min) * plotAreaItem.width
    }
    function xPosition(value) {
        return (value - xAxis.min) / (xAxis.max - xAxis.min) * plotAreaItem.width
    }

    Text {
        x: frame.leftMargin
        y: 4
        text: frame.unit ? frame.title + "  ·  " + frame.unit : frame.title
        color: Theme.textSecondary
        font.pixelSize: Theme.headingSize
        font.weight: Font.DemiBold
    }

    Item {
        id: plotAreaItem
        x: frame.leftMargin
        y: frame.topMargin
        width: Math.max(0, frame.width - frame.leftMargin - frame.rightMargin)
        height: Math.max(0, frame.height - frame.topMargin - frame.bottomMargin)
    }

    Rectangle {
        x: plotAreaItem.x - 1
        y: plotAreaItem.y - 1
        width: plotAreaItem.width + 2
        height: plotAreaItem.height + 2
        color: "transparent"
        border.color: Theme.axis
        border.width: 1
    }

    Repeater {
        model: frame.yAxis ? frame.yAxis.labels(frame.yAxis.min, frame.yAxis.max, plotAreaItem.height, frame.ySpacing) : []
        Text {
            required property real modelData
            x: frame.leftMargin - 6 - width
            y: plotAreaItem.y + frame.yPosition(modelData) - height / 2
            text: frame.yAxis.label(modelData)
            color: Theme.textSecondary
            font.pixelSize: Theme.axisLabelSize
            font.features: { "tnum": 1 }
        }
    }

    Repeater {
        model: frame.xLabels && frame.frequencyAxis
               ? frame.frequencyAxis.labels(frame.frequencyAxis.min, frame.frequencyAxis.max, plotAreaItem.width, frame.frequencySpacing)
               : []
        Text {
            required property real modelData
            x: plotAreaItem.x + frame.frequencyPosition(modelData) - width / 2
            y: plotAreaItem.y + plotAreaItem.height + 4
            text: frame.frequencyAxis.label(modelData)
            color: Theme.textSecondary
            font.pixelSize: Theme.axisLabelSize
            font.features: { "tnum": 1 }
        }
    }

    Repeater {
        model: frame.xLabels && frame.xAxis
               ? frame.xAxis.labels(frame.xAxis.min, frame.xAxis.max, plotAreaItem.width, frame.xSpacing)
               : []
        Text {
            required property real modelData
            x: plotAreaItem.x + frame.xPosition(modelData) - width / 2
            y: plotAreaItem.y + plotAreaItem.height + 4
            text: frame.xAxis.label(modelData)
            color: Theme.textSecondary
            font.pixelSize: Theme.axisLabelSize
            font.features: { "tnum": 1 }
        }
    }

    // the X unit, in the corner below the Y labels
    Text {
        visible: frame.xLabels && frame.xUnit.length > 0
        x: 6
        y: plotAreaItem.y + plotAreaItem.height + 4
        text: frame.xUnit
        color: Theme.textSecondary
        font.pixelSize: Theme.axisLabelSize
    }
}
