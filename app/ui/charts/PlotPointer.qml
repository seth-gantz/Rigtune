// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import App.Charts

// Pointer handling of a plot (DESIGN.md §5.5): the crosshair follows the
// pointer, a click pins it, the wheel zooms the frequency (or X) axis around
// the pointer and Shift+wheel the Y axis, dragging pans, double-click
// resets both axes. A pinch on a trackpad or touchscreen zooms as the
// wheel does, around the fingers.
MouseArea {
    id: pointer

    property FrequencyAxis frequencyAxis
    property ValueAxis xAxis
    property ValueAxis yAxis

    property real lastX: 0
    property real lastY: 0
    property bool dragged: false
    // the crosshair before the last click, which a double-click puts back:
    // its first click toggled the pin
    property bool pinnedBefore: false
    property real crosshairBefore: NaN

    hoverEnabled: true
    acceptedButtons: Qt.LeftButton

    function follow(x) {
        if (frequencyAxis && !frequencyAxis.crosshairPinned)
            frequencyAxis.crosshair = frequencyAxis.toFrequency(x, width)
    }

    onPressed: (mouse) => {
        lastX = mouse.x
        lastY = mouse.y
        dragged = false
    }
    onPositionChanged: (mouse) => {
        if (pressed) {
            const dx = mouse.x - lastX, dy = mouse.y - lastY
            if (Math.abs(dx) + Math.abs(dy) > 0)
                dragged = true
            if (frequencyAxis)
                frequencyAxis.pan(dx, width)
            if (xAxis)
                xAxis.pan(dx, width)
            if (yAxis)
                yAxis.pan(dy, height)
            lastX = mouse.x
            lastY = mouse.y
        }
        follow(mouse.x)
    }
    onExited: {
        if (frequencyAxis && !frequencyAxis.crosshairPinned)
            frequencyAxis.crosshair = NaN
    }
    onClicked: (mouse) => {
        if (dragged || !frequencyAxis)
            return
        pinnedBefore = frequencyAxis.crosshairPinned
        crosshairBefore = frequencyAxis.crosshair
        frequencyAxis.crosshairPinned = !frequencyAxis.crosshairPinned
        if (frequencyAxis.crosshairPinned)
            frequencyAxis.crosshair = frequencyAxis.toFrequency(mouse.x, width)
    }
    onDoubleClicked: {
        if (frequencyAxis) {
            frequencyAxis.crosshairPinned = pinnedBefore
            if (pinnedBefore)
                frequencyAxis.crosshair = crosshairBefore
            frequencyAxis.reset()
        }
        if (xAxis)
            xAxis.reset()
        if (yAxis)
            yAxis.reset()
    }
    onWheel: (wheel) => {
        // some platforms turn Shift+wheel into a horizontal wheel
        const delta = wheel.angleDelta.y !== 0 ? wheel.angleDelta.y : wheel.angleDelta.x
        const factor = Math.pow(1.0015, delta)
        if (wheel.modifiers & Qt.ShiftModifier) {
            if (yAxis)
                yAxis.zoom(factor, wheel.y, height)
        } else if (frequencyAxis) {
            frequencyAxis.zoom(factor, wheel.x, width)
        } else if (xAxis) {
            xAxis.zoom(factor, wheel.x, width)
        }
    }

    PinchHandler {
        id: pinch
        objectName: "plotPinch"
        target: null
        onScaleChanged: (delta) => {
            const x = pinch.centroid.position.x
            if (pointer.frequencyAxis)
                pointer.frequencyAxis.zoom(delta, x, pointer.width)
            else if (pointer.xAxis)
                pointer.xAxis.zoom(delta, x, pointer.width)
        }
    }
}
