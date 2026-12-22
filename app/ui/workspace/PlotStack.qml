// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Charts
import App.ViewModels
import App.Ui

// The plot stack (DESIGN.md §5.2–§5.5, §5.9): the smoothing control, the
// banner, 1 to 4 plots from the layout sharing one frequency axis, the
// dividers between them, the crosshair readout and the empty states.
Pane {
    id: stack

    required property AppViewModel app
    property bool modalOpen: false
    readonly property TracesViewModel traces: app.traces
    // the layout's plots, and while Compare shows the difference, its plot
    // directly below Magnitude (first without one), taking a quarter (§8);
    // with a Phase plot, the phase difference below it too, and the two
    // take a fifth each (D76)
    readonly property bool differenceShown: app.compare.differenceTraces.length > 0
    readonly property var plots: {
        const list = app.layout.plots
        if (!differenceShown)
            return list
        const phase = list.findIndex(p => p.type === LayoutViewModel.Phase)
        const share = phase >= 0 ? 0.2 : 0.25
        const rest = 1 - (phase >= 0 ? 2 : 1) * share
        const scaled = list.map(p => ({type: p.type, share: p.share * rest}))
        if (phase >= 0)
            scaled.splice(phase + 1, 0, {type: LayoutViewModel.CompareDifferencePhase, share: share})
        const magnitude = scaled.findIndex(p => p.type === LayoutViewModel.Magnitude)
        scaled.splice(magnitude + 1, 0, {type: LayoutViewModel.CompareDifference, share: share})
        return scaled
    }
    // the plots' heights, from the layout until a divider is dragged
    property var shares: []
    // true while saveImage() grabs the plots: the image's legend shows
    property bool capturing: false
    readonly property int dividerSize: 6

    function focusFirst() {
        plotColumn.forceActiveFocus(Qt.TabFocusReason)
    }
    function resetView() {
        sharedAxis.reset()
        for (let i = 0; i < plotRepeater.count; ++i) {
            const entry = plotRepeater.itemAt(i)
            if (entry)
                entry.resetView()
        }
    }
    function resetShares() {
        shares = plots.map(p => p.share)
    }

    // What a layout preset keeps of the stack itself (§13): the heights,
    // the frequency range, and each plot's settings and ranges.
    // a delegate's PlotSlot: its first child
    // Export ▸ Plot image (§15, D70): the plots at twice their size, with
    // the shown traces' names and colours drawn in. A pinned crosshair
    // and its readout stay; the pointer's crosshair doesn't.
    function saveImage(file) {
        const hover = sharedAxis.crosshairPinned ? NaN : sharedAxis.crosshair
        if (!isNaN(hover))
            sharedAxis.crosshair = NaN
        stack.capturing = true
        plotArea.grabToImage((result) => {
            stack.capturing = false
            if (!isNaN(hover) && !sharedAxis.crosshairPinned && isNaN(sharedAxis.crosshair))
                sharedAxis.crosshair = hover
            stack.app.importExport.imageWritten(file, result.saveToFile(file))
        }, Qt.size(plotArea.width * 2, plotArea.height * 2))
    }

    function slotAt(i) {
        const entry = plotRepeater.itemAt(i)
        return entry ? entry.children[0] as PlotSlot : null
    }
    function viewState() {
        const list = []
        for (let i = 0; i < plotRepeater.count; ++i) {
            const slot = slotAt(i)
            if (slot && !slot.difference)
                list.push(slot.viewState())
        }
        return {
            shares: differenceShown ? [] : shares.slice(),
            frequency: [sharedAxis.min, sharedAxis.max],
            plots: list
        }
    }
    // Lists in `state` come from C++ as sequences, not JS arrays: hence
    // Array.from. Unusable values are left out (the axes clamp the rest).
    function applyViewState(state) {
        const list = state.plots ? Array.from(state.plots) : []
        let n = 0
        for (let i = 0; i < plotRepeater.count; ++i) {
            const slot = slotAt(i)
            if (slot && !slot.difference)
                slot.applyViewState(list[n++])
        }
        const saved = state.shares ? Array.from(state.shares) : []
        if (!differenceShown && saved.length === shares.length
                && saved.every(share => typeof share === "number" && share > 0 && share <= 1)) {
            const total = saved.reduce((a, b) => a + b, 0)
            shares = saved.map(share => share / total)
        }
        const frequency = state.frequency ? Array.from(state.frequency) : []
        if (frequency.length === 2)
            sharedAxis.setRange(Number(frequency[0]), Number(frequency[1]))
    }
    Connections {
        target: stack.app.presets
        // the layout's plots are rebuilt first
        function onViewStateRestored(view) {
            Qt.callLater(() => stack.applyViewState(view))
        }
    }
    onPlotsChanged: resetShares()
    Component.onCompleted: resetShares()

    padding: 0
    background: Rectangle {
        color: Theme.window
    }
    Accessible.role: Accessible.Pane
    Accessible.name: qsTr("Plots")

    FrequencyAxis {
        id: sharedAxis
        objectName: "sharedAxis"
    }

    // the plot types that read a reference (transfer function data)
    function needsReference(type) {
        return [LayoutViewModel.Magnitude, LayoutViewModel.Phase, LayoutViewModel.Coherence,
                LayoutViewModel.GroupDelay, LayoutViewModel.ImpulseResponse,
                LayoutViewModel.StepResponse].indexOf(type) >= 0
    }
    function isFrequency(type) {
        return [LayoutViewModel.Magnitude, LayoutViewModel.Phase, LayoutViewModel.Coherence,
                LayoutViewModel.GroupDelay, LayoutViewModel.Rta,
                LayoutViewModel.SpectrogramPlot].indexOf(type) >= 0
    }
    // the FrequencyPlot types shown, in stack order, for the readout
    readonly property var readoutTypes: {
        const map = {}
        map[LayoutViewModel.Magnitude] = FrequencyPlot.Magnitude
        map[LayoutViewModel.Phase] = FrequencyPlot.Phase
        map[LayoutViewModel.Coherence] = FrequencyPlot.Coherence
        map[LayoutViewModel.GroupDelay] = FrequencyPlot.GroupDelay
        map[LayoutViewModel.Rta] = FrequencyPlot.Rta
        return plots.filter(p => map[p.type] !== undefined).map(p => map[p.type])
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Smoothing [1/12 oct ▾]          [Export image] [⋯ Plots]
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            Layout.leftMargin: 12
            Layout.rightMargin: 8
            spacing: 6
            Label {
                text: qsTr("Smoothing")
                color: Theme.textSecondary
            }
            ComboBox {
                model: stack.app.layout.smoothingNames
                currentIndex: stack.app.layout.smoothing
                onActivated: (index) => stack.app.layout.smoothing = index
                focusPolicy: Qt.TabFocus
                Layout.preferredWidth: 120
                Accessible.name: qsTr("Smoothing")
                ToolTip.visible: hovered
                ToolTip.delay: 700
                ToolTip.text: qsTr("Smooths every frequency plot to 1/N octave. Off shows every FFT bin.")
            }
            Item {
                Layout.fillWidth: true
            }
            IconButton {
                objectName: "exportImage"
                iconName: "download"
                text: qsTr("Export image")
                tip: qsTr("Save the plots as a PNG image, with a legend")
                onClicked: stack.app.commands.trigger("file.exportImage")
            }
            IconButton {
                id: plotsButton
                iconName: "layout-grid"
                text: qsTr("Plots")
                tip: qsTr("Choose the plots of the Custom layout")
                onClicked: plotsEditor.open()
                PlotsEditor {
                    id: plotsEditor
                    layout: stack.app.layout
                    x: plotsButton.width - width
                    y: plotsButton.height + 4
                }
            }
        }

        CompareBar {
            app: stack.app
            modalOpen: stack.modalOpen
            Layout.fillWidth: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.bottomMargin: visible ? 6 : 0
        }

        BannerBar {
            banners: stack.app.banners
            Layout.fillWidth: true
        }

        Item {
            id: plotArea
            objectName: "plotArea"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.bottomMargin: 8

            readonly property real available: height - stack.dividerSize * Math.max(0, stack.plots.length - 1)

            // the image's background, between the plots (§15)
            Rectangle {
                anchors.fill: parent
                visible: stack.capturing
                color: Theme.window
            }

            Column {
                id: plotColumn
                objectName: "plotColumn"
                anchors.fill: parent
                activeFocusOnTab: true
                Accessible.role: Accessible.Chart
                // §17.2: "Magnitude plot, 3 traces, 20 hertz to 20 kilohertz,
                // crosshair at 1.25 kilohertz"; the values are in the readout
                Accessible.name: stack.app.layout.plotSummary(stack.plots, stack.traces.visibleCount, sharedAxis.min,
                                                              sharedAxis.max, sharedAxis.crosshair,
                                                              sharedAxis.crosshairPinned)
                Accessible.description: qsTr("Arrow keys move the crosshair, Enter pins it.")

                // keyboard (§5.5): ←/→ 1/48 octave (Shift: 1/6), Enter pins,
                // Esc unpins, + and − zoom around the crosshair
                // A pinned crosshair takes Esc before the compare bar (D66).
                Keys.onShortcutOverride: (event) => event.accepted = event.key === Qt.Key_Escape && sharedAxis.crosshairPinned
                Keys.onPressed: (event) => {
                    const big = event.modifiers & Qt.ShiftModifier
                    if (isNaN(sharedAxis.crosshair) && (event.key === Qt.Key_Left || event.key === Qt.Key_Right))
                        sharedAxis.crosshair = 1000
                    switch (event.key) {
                    case Qt.Key_Left:
                        sharedAxis.stepCrosshair(big ? -1 / 6 : -1 / 48)
                        break
                    case Qt.Key_Right:
                        sharedAxis.stepCrosshair(big ? 1 / 6 : 1 / 48)
                        break
                    case Qt.Key_Return:
                    case Qt.Key_Enter:
                        sharedAxis.crosshairPinned = !sharedAxis.crosshairPinned
                        break
                    case Qt.Key_Escape:
                        if (!sharedAxis.crosshairPinned)
                            return
                        sharedAxis.crosshairPinned = false
                        break
                    case Qt.Key_Plus:
                    case Qt.Key_Equal:
                    case Qt.Key_Minus: {
                        const w = Math.max(1, plotColumn.width - 64)
                        const x = isNaN(sharedAxis.crosshair) ? w / 2 : sharedAxis.toPosition(sharedAxis.crosshair, w)
                        sharedAxis.zoom(event.key === Qt.Key_Minus ? 1 / 1.25 : 1.25, x, w)
                        break
                    }
                    default:
                        return
                    }
                    event.accepted = true
                }

                Repeater {
                    id: plotRepeater
                    model: stack.plots

                    delegate: Column {
                        id: entry
                        required property var modelData
                        required property int index
                        readonly property bool last: index === stack.plots.length - 1

                        function resetView() {
                            plotSlot.resetView()
                        }

                        width: plotColumn.width

                        // first: slotAt() finds it there
                        PlotSlot {
                            id: plotSlot
                            objectName: "plotSlot" + entry.index
                            width: parent.width
                            height: Math.max(40, plotArea.available * (stack.shares[entry.index] || 0))
                            app: stack.app
                            plotType: entry.modelData.type
                            axis: sharedAxis
                            // only the bottom frequency plot labels the shared axis
                            xLabels: {
                                for (let i = entry.index + 1; i < stack.plots.length; ++i) {
                                    if (stack.isFrequency(stack.plots[i].type))
                                        return false
                                }
                                return true
                            }
                        }

                        // the divider: drag to resize, double-click restores
                        Rectangle {
                            visible: !entry.last
                            width: parent.width
                            height: stack.dividerSize
                            color: dividerArea.containsMouse || dividerArea.pressed ? Qt.alpha(Theme.accent, 0.5) : "transparent"
                            MouseArea {
                                id: dividerArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.SplitVCursor
                                property real startY: 0
                                property var startShares: []
                                onPressed: (mouse) => {
                                    startY = mapToItem(plotArea, mouse.x, mouse.y).y
                                    startShares = stack.shares.slice()
                                }
                                onPositionChanged: (mouse) => {
                                    if (!pressed)
                                        return
                                    const dy = mapToItem(plotArea, mouse.x, mouse.y).y - startY
                                    const d = dy / Math.max(1, plotArea.available)
                                    const i = entry.index
                                    const total = startShares[i] + startShares[i + 1]
                                    const minimum = 48 / Math.max(1, plotArea.available)
                                    const a = Math.min(total - minimum, Math.max(minimum, startShares[i] + d))
                                    const list = startShares.slice()
                                    list[i] = a
                                    list[i + 1] = total - a
                                    stack.shares = list
                                }
                                onDoubleClicked: stack.resetShares()
                            }
                        }
                    }
                }
            }

            // the exported image's legend (§15): the shown traces, top left
            Rectangle {
                id: imageLegend
                objectName: "imageLegend"
                visible: stack.capturing
                x: 60
                y: 30
                z: 2
                width: legendColumn.implicitWidth + 16
                height: legendColumn.implicitHeight + 12
                radius: 4
                color: Theme.chartSurface
                border.color: Theme.grid
                Column {
                    id: legendColumn
                    x: 8
                    y: 6
                    spacing: 2
                    Repeater {
                        model: stack.traces
                        delegate: Row {
                            id: legendRow
                            required property string name
                            required property color traceColor
                            required property bool shown
                            visible: shown
                            spacing: 6
                            Rectangle {
                                width: 12
                                height: 3
                                radius: 1
                                color: legendRow.traceColor
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Label {
                                text: legendRow.name
                                color: Theme.textPrimary
                            }
                        }
                    }
                }
            }

            // the crosshair readout (§5.5): top right, top left while the
            // pointer is in the right third
            ReadoutBox {
                id: readoutBox
                objectName: "readout"
                traces: stack.traces.chartTraces
                types: stack.readoutTypes
                differenceTraces: stack.app.compare.differenceTraces
                frequency: sharedAxis.crosshair
                pointsPerOctave: stack.app.layout.pointsPerOctave
                feet: !stack.app.appearance.metricUnits
                visible: !isNaN(sharedAxis.crosshair) && stack.readoutTypes.length > 0 && rowCount > 0
                y: 30
                // top right in an exported image, where the legend is left
                x: !stack.capturing && sharedAxis.toPosition(sharedAxis.crosshair, plotArea.width - 64) + 52 > plotArea.width * 2 / 3
                   ? 60 : plotArea.width - width - 20
            }

            // In the middle of the plot area, but never over a plot's header
            // row, its name and [⋯] (D83): centred in the body of the plot
            // that holds the middle. With an even number of equal plots the
            // middle is where a header starts.
            EmptyState {
                objectName: "emptyState"
                anchors.horizontalCenter: parent.horizontalCenter
                y: {
                    const header = 24   // PlotFrame.topMargin
                    const middle = plotArea.height / 2
                    let top = 0
                    let bottom = plotArea.height
                    for (let i = 0; i < plotRepeater.count; ++i) {
                        const entry = plotRepeater.itemAt(i)
                        if (entry && (middle < entry.y + entry.height || i === plotRepeater.count - 1)) {
                            top = entry.y + header
                            bottom = entry.y + entry.children[0].height
                            break
                        }
                    }
                    return Math.max(top, Math.min(bottom - height, (top + bottom - height) / 2))
                }
                width: Math.min(parent.width - 40, 460)
                app: stack.app
                plotTypes: stack.plots.map(p => p.type)
            }

            // D40: the software renderer draws no chart geometry
            Label {
                visible: GraphicsInfo.api === GraphicsInfo.Software
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottomMargin: 36
                width: Math.min(parent.width - 40, 520)
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                color: Theme.warningText
                text: qsTr("The plots need hardware graphics (OpenGL, Metal, Direct3D or Vulkan), and this window runs on Qt's software renderer, so no traces are drawn.")
            }
        }
    }
}
