// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import App.Charts
import App.Ui

// The crosshair line (DESIGN.md §5.5, §9.4): 1 px, textSecondary, through
// every frequency plot at the shared axis's crosshair frequency.
Rectangle {
    id: line
    required property FrequencyAxis axis

    readonly property real frequency: axis ? axis.crosshair : NaN
    readonly property real position: axis ? Math.log(frequency / axis.min) / Math.log(axis.max / axis.min) * parent.width : NaN

    visible: !isNaN(position) && position >= 0 && position <= parent.width
    x: Math.floor(position)
    width: 1
    height: parent.height
    color: Theme.textSecondary

    // the pinned marker on the axis
    Rectangle {
        visible: line.axis !== null && line.axis.crosshairPinned
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        width: 7
        height: 7
        rotation: 45
        color: Theme.textSecondary
    }
}
