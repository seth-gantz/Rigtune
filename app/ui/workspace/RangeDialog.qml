// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Charts
import App.Ui

// A plot's "Set range…" (DESIGN.md §5.2): its axes' ranges as exact
// numbers. The axes keep their limits, so a value past one stops there.
// The frequency range belongs to the whole stack, as zoom does.
AppDialog {
    id: dialog

    property PlotFrame frame: null

    readonly property bool frequency: frame !== null && frame.frequencyAxis !== null
    readonly property string xUnit: frequency ? qsTr("Hz") : frame ? frame.xUnit : ""
    readonly property string yUnit: frame && frame.yAxis ? frame.yAxis.unit : ""

    title: qsTr("Set range")
    width: 400
    standardButtons: Dialog.Ok | Dialog.Cancel

    function xMin() {
        return frequency ? frame.frequencyAxis.min : frame.xAxis.min
    }
    function xMax() {
        return frequency ? frame.frequencyAxis.max : frame.xAxis.max
    }
    function number(value) {
        return String(Math.round(value * 100) / 100)
    }
    // a typed number, with a point or a comma; NaN if it is not one
    function parse(text) {
        const trimmed = text.trim().replace(",", ".")
        return /^[-+]?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?$/.test(trimmed) ? Number(trimmed) : NaN
    }

    onAboutToShow: {
        if (!frame)
            return
        xFrom.text = number(xMin())
        xTo.text = number(xMax())
        yFrom.text = number(frame.yAxis.min)
        yTo.text = number(frame.yAxis.max)
        xFrom.forceActiveFocus()
        xFrom.selectAll()
    }
    onAccepted: {
        if (!frame)
            return
        const x0 = parse(xFrom.text), x1 = parse(xTo.text)
        const y0 = parse(yFrom.text), y1 = parse(yTo.text)
        if (!isNaN(x0) && !isNaN(x1)) {
            if (frequency)
                frame.frequencyAxis.setRange(x0, x1)
            else if (frame.xAxis)
                frame.xAxis.setRange(x0, x1)
        }
        if (!isNaN(y0) && !isNaN(y1) && frame.yAxis)
            frame.yAxis.setRange(y0, y1)
    }

    GridLayout {
        width: parent.width
        columns: 4
        columnSpacing: 8
        rowSpacing: 8

        Label {
            text: dialog.frequency ? qsTr("Frequency") : qsTr("Time")
        }
        TextField {
            id: xFrom
            objectName: "rangeXFrom"
            Layout.fillWidth: true
            inputMethodHints: Qt.ImhFormattedNumbersOnly
            Accessible.name: (dialog.frequency ? qsTr("Frequency from") : qsTr("Time from")) + ", " + dialog.xUnit
        }
        TextField {
            id: xTo
            objectName: "rangeXTo"
            Layout.fillWidth: true
            inputMethodHints: Qt.ImhFormattedNumbersOnly
            Accessible.name: (dialog.frequency ? qsTr("Frequency to") : qsTr("Time to")) + ", " + dialog.xUnit
        }
        Label {
            text: dialog.xUnit
            color: Theme.textSecondary
        }
        Label {
            text: dialog.frame ? dialog.frame.title : ""
        }
        TextField {
            id: yFrom
            objectName: "rangeYFrom"
            Layout.fillWidth: true
            inputMethodHints: Qt.ImhFormattedNumbersOnly
            Accessible.name: qsTr("%1 from").arg(dialog.frame ? dialog.frame.title : "") + (dialog.yUnit ? ", " + dialog.yUnit : "")
        }
        TextField {
            id: yTo
            objectName: "rangeYTo"
            Layout.fillWidth: true
            inputMethodHints: Qt.ImhFormattedNumbersOnly
            Accessible.name: qsTr("%1 to").arg(dialog.frame ? dialog.frame.title : "") + (dialog.yUnit ? ", " + dialog.yUnit : "")
        }
        Label {
            text: dialog.yUnit
            color: Theme.textSecondary
        }
        Label {
            visible: dialog.frequency
            text: qsTr("The frequency range is the same on every plot.")
            color: Theme.textSecondary
            wrapMode: Text.Wrap
            Layout.columnSpan: 4
            Layout.fillWidth: true
        }
    }
}
