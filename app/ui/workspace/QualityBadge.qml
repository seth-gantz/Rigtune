// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import App.ViewModels
import App.Ui

// The quality badge (DESIGN.md §5.6, D7): the trace's mean coherence in
// words, with an icon and the number, so colour is never the only cue.
// "RTA" for a measurement without a reference; "Paused" for a paused one.
Row {
    id: badge

    property int quality: TracesViewModel.NoQuality
    property int percent: 0
    property bool rtaOnly: false
    property bool paused: false

    readonly property var look: {
        switch (quality) {
        case TracesViewModel.Good: return ["circle-check", qsTr("Good"), Theme.good]
        case TracesViewModel.Fair: return ["triangle-alert", qsTr("Fair"), Theme.warningText]
        case TracesViewModel.Poor: return ["circle-x", qsTr("Poor"), Theme.critical]
        }
        return ["", "", Theme.textSecondary]
    }

    // whether there is anything to show: a row that hides the badge for
    // its own reasons uses this too, or "-1%" shows (TraceRow)
    readonly property bool hasContent: paused || rtaOnly || quality !== TracesViewModel.NoQuality

    objectName: "qualityBadge"
    spacing: 3
    visible: hasContent

    Icon {
        visible: !badge.paused && !badge.rtaOnly && badge.look[0] !== ""
        iconName: badge.look[0]
        size: 14
        color: badge.look[2]
        anchors.verticalCenter: parent.verticalCenter
    }
    Label {
        text: badge.paused ? qsTr("Paused")
              : badge.rtaOnly ? qsTr("RTA")
              : badge.look[1] + " " + badge.percent + "%"
        color: badge.paused || badge.rtaOnly ? Theme.textSecondary : badge.look[2]
        font.pixelSize: Theme.headingSize
        font.features: { "tnum": 1 }
        anchors.verticalCenter: parent.verticalCenter
    }

    HoverHandler {
        id: hover
    }
    ToolTip.visible: hover.hovered && !badge.paused && !badge.rtaOnly
    ToolTip.delay: 700
    ToolTip.text: qsTr("How much of the mic signal is explained by the reference. Low values mean noise, reflections or a wrong delay.")
}
