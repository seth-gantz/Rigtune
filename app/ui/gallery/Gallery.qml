// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import App.Charts
import App.Ui

// The chart gallery (PLAN.md §2.2): every plot type on its own page, with
// synthetic data or live measurements of the simulated interface.
Window {
    id: window

    // set by tools/chart-gallery/main.cpp
    required property var controller
    property bool dark: true
    property string page: "tf"
    property int pointsPerOctave: 12

    readonly property var pages: [
        { name: "tf", title: "Transfer function", live: false },
        { name: "groupdelay", title: "Group delay", live: false },
        { name: "rta", title: "RTA", live: false },
        { name: "impulse", title: "Impulse", live: false },
        { name: "step", title: "Step", live: false },
        { name: "table", title: "Values table", live: false },
        { name: "level", title: "Level", live: true },
        { name: "spectrogram", title: "Spectrogram", live: true },
        { name: "stress", title: "Stress: 4 live TF", live: true }
    ]
    readonly property var smoothings: [
        { ppo: 3, title: "1/3" }, { ppo: 6, title: "1/6" }, { ppo: 12, title: "1/12" },
        { ppo: 24, title: "1/24" }, { ppo: 48, title: "1/48" }, { ppo: 0, title: "Off" }
    ]

    function isLive(name) {
        for (const p of pages) {
            if (p.name === name)
                return p.live
        }
        return false
    }

    width: 1280
    height: 800
    visible: true
    title: "Chart gallery"
    color: Theme.window

    onDarkChanged: applyTheme()
    Component.onCompleted: applyTheme()
    function applyTheme() {
        Theme.dark = dark
        controller.setColors(Theme.traceColors)
    }

    Binding {
        target: window.controller
        property: "measuring"
        value: window.isLive(window.page)
    }

    // one axis for every frequency plot, as in a plot stack (§5.2); the id
    // differs from PlotFrame's frequencyAxis property, which would shadow it
    FrequencyAxis {
        id: sharedAxis
    }

    // the stress page sweeps the crosshair, so that every frame has
    // something new to draw while the benchmark measures frame intervals
    SequentialAnimation {
        running: window.page === "stress"
        loops: Animation.Infinite
        NumberAnimation { target: sharedAxis; property: "crosshair"; from: 20; to: 20000; duration: 4000; easing.type: Easing.InOutSine }
        NumberAnimation { target: sharedAxis; property: "crosshair"; from: 20000; to: 20; duration: 4000; easing.type: Easing.InOutSine }
    }

    component Chip: Rectangle {
        id: chip
        property string text
        property bool selected
        signal clicked
        height: 28
        width: label.implicitWidth + 20
        radius: 4
        color: selected ? Theme.accent : (area.containsMouse ? Theme.grid : "transparent")
        Text {
            id: label
            anchors.centerIn: parent
            text: chip.text
            color: chip.selected ? Theme.chartSurface : Theme.textPrimary
            font.pixelSize: Theme.bodySize
        }
        MouseArea {
            id: area
            anchors.fill: parent
            hoverEnabled: true
            onClicked: chip.clicked()
        }
    }

    Rectangle {
        id: bar
        width: parent.width
        height: 72
        color: Theme.panel

        Flow {
            x: 8
            y: 4
            width: parent.width - 16
            spacing: 4
            Repeater {
                model: window.pages
                Chip {
                    required property var modelData
                    text: modelData.title
                    selected: window.page === modelData.name
                    onClicked: window.page = modelData.name
                }
            }
            Item { width: 16; height: 1 }
            Chip {
                text: window.dark ? "Light theme" : "Dark theme"
                onClicked: window.dark = !window.dark
            }
            Item { width: 16; height: 1 }
            Text {
                height: 28
                verticalAlignment: Text.AlignVCenter
                text: "Smoothing"
                color: Theme.textSecondary
                font.pixelSize: Theme.bodySize
            }
            Repeater {
                model: window.smoothings
                Chip {
                    required property var modelData
                    text: modelData.title
                    selected: window.pointsPerOctave === modelData.ppo
                    onClicked: window.pointsPerOctave = modelData.ppo
                }
            }
        }
    }

    Loader {
        id: content
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 8
        sourceComponent: {
            switch (window.page) {
            case "groupdelay": return groupDelayPage
            case "rta": return rtaPage
            case "impulse": return impulsePage
            case "step": return stepPage
            case "table": return tablePage
            case "level": return levelPage
            case "spectrogram": return spectrogramPage
            case "stress": return stressPage
            }
            return tfPage
        }
    }

    Component {
        id: tfPage
        TransferFunctionStack {
            traces: window.controller.synthetic
            axis: sharedAxis
            pointsPerOctave: window.pointsPerOctave
        }
    }

    Component {
        id: groupDelayPage
        FrequencyPlotView {
            type: FrequencyPlot.GroupDelay
            traces: window.controller.synthetic
            axis: sharedAxis
            pointsPerOctave: window.pointsPerOctave
        }
    }

    Component {
        id: rtaPage
        Column {
            spacing: 2
            FrequencyPlotView {
                width: parent.width
                height: (parent.height - 2) / 2
                type: FrequencyPlot.Rta
                traces: window.controller.synthetic
                axis: sharedAxis
                pointsPerOctave: window.pointsPerOctave
                title: "RTA, line"
                xLabels: false
            }
            FrequencyPlotView {
                width: parent.width
                height: (parent.height - 2) / 2
                type: FrequencyPlot.Rta
                traces: window.controller.synthetic.slice(0, 1)
                axis: sharedAxis
                pointsPerOctave: window.pointsPerOctave === 0 ? 3 : window.pointsPerOctave
                title: "RTA, bars with peaks"
                plot.rtaStyle: FrequencyPlot.RtaBars
                plot.showPeaks: true
            }
        }
    }

    Component {
        id: impulsePage
        Column {
            spacing: 2
            TimePlotView {
                width: parent.width
                height: (parent.height - 2) / 2
                type: TimePlot.Impulse
                traces: window.controller.synthetic
                xLabels: true
            }
            TimePlotView {
                width: parent.width
                height: (parent.height - 2) / 2
                type: TimePlot.Impulse
                impulseLog: true
                traces: window.controller.synthetic
                title: "Impulse response, log"
            }
        }
    }

    Component {
        id: stepPage
        TimePlotView {
            type: TimePlot.Step
            traces: window.controller.synthetic
        }
    }

    Component {
        id: tablePage
        Row {
            spacing: 8
            FrequencyPlotView {
                id: tableMagnitude
                width: parent.width * 0.55
                height: parent.height
                type: FrequencyPlot.Magnitude
                traces: window.controller.synthetic
                axis: sharedAxis
                pointsPerOctave: window.pointsPerOctave
            }
            Rectangle {
                width: parent.width * 0.45 - 8
                height: parent.height
                color: Theme.chartSurface
                TableView {
                    id: table
                    anchors.fill: parent
                    anchors.margins: 8
                    anchors.topMargin: 32
                    clip: true
                    columnSpacing: 12
                    rowSpacing: 2
                    columnWidthProvider: () => 84
                    model: ValuesTableModel {
                        traces: window.controller.synthetic
                        type: FrequencyPlot.Magnitude
                        pointsPerOctave: window.pointsPerOctave
                    }
                    delegate: Text {
                        required property string display
                        text: display
                        color: Theme.textPrimary
                        font.pixelSize: Theme.bodySize
                        font.features: { "tnum": 1 }
                        width: 84
                        horizontalAlignment: Text.AlignRight
                    }
                }
                Row {
                    x: 8
                    y: 8
                    spacing: 12
                    Repeater {
                        model: table.columns
                        Text {
                            required property int index
                            width: 84
                            text: table.model.headerData(index, Qt.Horizontal)
                            color: Theme.textSecondary
                            font.pixelSize: Theme.headingSize
                            horizontalAlignment: Text.AlignRight
                        }
                    }
                }
            }
        }
    }

    Component {
        id: levelPage
        TimePlotView {
            type: TimePlot.Level
            traces: window.controller.live
        }
    }

    Component {
        id: spectrogramPage
        Column {
            spacing: 2
            SpectrogramView {
                width: parent.width
                height: (parent.height - 2) * 0.7
                trace: window.controller.live[0]
                axis: sharedAxis
                pointsPerOctave: window.pointsPerOctave
                xLabels: false
            }
            FrequencyPlotView {
                width: parent.width
                height: (parent.height - 2) * 0.3
                rightMargin: 64
                type: FrequencyPlot.Rta
                traces: window.controller.live
                axis: sharedAxis
                pointsPerOctave: window.pointsPerOctave
            }
        }
    }

    Component {
        id: stressPage
        TransferFunctionStack {
            traces: window.controller.live
            axis: sharedAxis
            pointsPerOctave: window.pointsPerOctave
        }
    }
}
