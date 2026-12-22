// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Charts
import App.ViewModels
import App.Ui

// The SPL panel (DESIGN.md §7): the followed measurement's name, Calibrate
// SPL… and Reset in its header; 1 to 8 tiles, each one of OSM's meters,
// with its limit; and under them the level over time.
Rectangle {
    id: panel

    required property AppViewModel app
    readonly property SplViewModel spl: app.spl

    // the level strip's settings, kept while the layout stays (D57)
    property int stripMinutes: 10
    readonly property var minuteChoices: [1, 5, 10]
    property int stripCurve: TimePlot.CurveA
    property int stripTime: TimePlot.Slow
    property bool stripPaused: false

    readonly property int columns: Math.min(4, spl.tileCount)
    readonly property int rows: Math.ceil(spl.tileCount / columns)
    // the tiles take what the strip leaves, up to their full size
    readonly property real tileHeight: Math.max(56, Math.min(128, (height - header.height - 110 - 8 * rows) / rows))

    color: Theme.chartSurface

    Accessible.role: Accessible.Grouping
    Accessible.name: spl.title

    RowLayout {
        id: header
        x: 52
        width: parent.width - x - 12
        height: 30
        spacing: 6

        Text {
            text: panel.spl.title
            color: Theme.textSecondary
            font.pixelSize: Theme.headingSize
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            Layout.fillWidth: true
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        Button {
            objectName: "splCalibrate"
            text: qsTr("Calibrate SPL…")
            flat: true
            enabled: panel.spl.hasSource
            focusPolicy: Qt.TabFocus
            onClicked: panel.app.commands.trigger("measure.calibrate")
        }
        Button {
            objectName: "splReset"
            text: qsTr("Reset")
            flat: true
            focusPolicy: Qt.TabFocus
            onClicked: panel.spl.reset()
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: qsTr("Start Leq and the maximums again (R also resets averages)")
        }
        IconButton {
            iconName: "ellipsis"
            tip: qsTr("SPL panel settings")
            onClicked: settingsMenu.popup()

            Menu {
                id: settingsMenu
                Menu {
                    title: qsTr("Tiles")
                    Repeater {
                        model: 8
                        MenuItem {
                            required property int index
                            text: index + 1
                            checkable: true
                            checked: panel.spl.tileCount === index + 1
                            onTriggered: panel.spl.tileCount = index + 1
                        }
                    }
                }
                MenuSeparator {}
                Menu {
                    title: qsTr("Level over time shows")
                    Repeater {
                        // [curve, time, text]
                        model: [[TimePlot.CurveA, TimePlot.Slow, qsTr("LA Slow")],
                                [TimePlot.CurveA, TimePlot.Fast, qsTr("LA Fast")],
                                [TimePlot.CurveC, TimePlot.Slow, qsTr("LC Slow")],
                                [TimePlot.CurveC, TimePlot.Fast, qsTr("LC Fast")],
                                [TimePlot.CurveZ, TimePlot.Slow, qsTr("LZ Slow")],
                                [TimePlot.CurveZ, TimePlot.Fast, qsTr("LZ Fast")]]
                        MenuItem {
                            required property var modelData
                            text: modelData[2]
                            checkable: true
                            checked: panel.stripCurve === modelData[0] && panel.stripTime === modelData[1]
                            onTriggered: {
                                panel.stripCurve = modelData[0]
                                panel.stripTime = modelData[1]
                            }
                        }
                    }
                }
                Menu {
                    title: qsTr("Level over time span")
                    Repeater {
                        model: panel.minuteChoices
                        MenuItem {
                            required property int modelData
                            text: qsTr("%1 min").arg(modelData)
                            checkable: true
                            checked: panel.stripMinutes === modelData
                            onTriggered: panel.stripMinutes = modelData
                        }
                    }
                }
                MenuItem {
                    text: panel.stripPaused ? qsTr("Resume level over time") : qsTr("Pause level over time")
                    onTriggered: panel.stripPaused = !panel.stripPaused
                }
            }
        }
    }

    // no measurement to follow (§5.9: the next step, with its button)
    ColumnLayout {
        visible: !panel.spl.hasSource
        anchors.centerIn: parent
        spacing: 8
        Label {
            text: qsTr("Add a measurement to see its levels.")
            color: Theme.textSecondary
            Layout.alignment: Qt.AlignHCenter
        }
        Button {
            text: qsTr("New measurement")
            Layout.alignment: Qt.AlignHCenter
            onClicked: panel.app.commands.trigger("measure.new")
        }
    }

    GridLayout {
        id: tiles
        visible: panel.spl.hasSource
        x: 52
        y: header.height
        width: parent.width - x - 12
        columns: panel.columns
        rowSpacing: 8
        columnSpacing: 8

        Repeater {
            model: panel.spl
            SplTile {
                spl: panel.spl
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: panel.tileHeight
            }
        }
    }

    TimePlotView {
        objectName: "splLevel"
        // its title, axis and some data need 96 px; a shorter slot, as at
        // the minimum window size with a banner (§17.3), shows the tiles only
        visible: panel.spl.hasSource && height >= 96
        type: TimePlot.Level
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.top: tiles.bottom
        anchors.topMargin: 4
        color: "transparent"
        traces: panel.spl.levelTraces
        levelSpl: panel.spl.calibrated
        timeRange: [-60 * panel.stripMinutes, 0]
        customTitle: {
            const names = {}
            names[TimePlot.CurveA] = "A"
            names[TimePlot.CurveC] = "C"
            names[TimePlot.CurveZ] = "Z"
            const time = panel.stripTime === TimePlot.Fast ? qsTr("Fast") : qsTr("Slow")
            const what = qsTr("L%1 %2").arg(names[panel.stripCurve]).arg(time)
            return panel.stripPaused ? qsTr("Level over time (%1), paused").arg(what)
                                     : qsTr("Level over time (%1)").arg(what)
        }
        plot.levelCurve: panel.stripCurve
        plot.levelTime: panel.stripTime
        plot.levelPaused: panel.stripPaused
    }
}
