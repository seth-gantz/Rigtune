// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The plot stack's empty states (DESIGN.md §5.9): what to do next, and the
// button for it.
ColumnLayout {
    id: emptyState

    required property AppViewModel app
    property var plotTypes: []
    readonly property TracesViewModel traces: app.traces

    readonly property bool hasTransferPlot: plotTypes.some(t => t === LayoutViewModel.Magnitude
                                                            || t === LayoutViewModel.Phase
                                                            || t === LayoutViewModel.Coherence
                                                            || t === LayoutViewModel.GroupDelay
                                                            || t === LayoutViewModel.ImpulseResponse
                                                            || t === LayoutViewModel.StepResponse)

    // which state, if any: "none", "start", "hidden", "signal"
    readonly property string which: {
        if (traces.count === 0)
            return "none"
        if (traces.visibleCount === 0)
            return "hidden"
        if (!traces.measuring && traces.snapshotCount === 0)
            return "start"
        if (traces.measuring && hasTransferPlot && !app.generator.playing && !traces.anySignal
                && traces.transferTraces.length > 0)
            return "signal"
        return ""
    }

    visible: which !== ""
    spacing: 12

    Accessible.role: Accessible.StaticText
    Accessible.name: message.text

    Label {
        id: message
        text: {
            switch (emptyState.which) {
            case "none": return qsTr("Nothing to show yet. Run Setup to connect your interface, or add a measurement.")
            case "start": return qsTr("Press Start (Space) to begin measuring.")
            case "hidden": return qsTr("All traces are hidden. Show them in the Traces panel.")
            case "signal": return qsTr("Waiting for a signal. Start the test signal, or play music through the system: any broadband signal works.")
            }
            return ""
        }
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
        font.pixelSize: Theme.bodySize + 2
        color: Theme.textPrimary
        Layout.fillWidth: true
    }
    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        spacing: 8
        Button {
            visible: emptyState.which === "none"
            text: qsTr("Open Setup")
            highlighted: true
            onClicked: emptyState.app.commands.trigger("measure.setup")
        }
        Button {
            visible: emptyState.which === "none"
            text: qsTr("New measurement")
            enabled: emptyState.app.commands.isEnabled("measure.new") && emptyState.app.inputs.count > 0
            onClicked: emptyState.app.commands.trigger("measure.new")
        }
        Button {
            visible: emptyState.which === "start"
            text: qsTr("Start")
            icon.source: "qrc:/icons/play.svg"
            icon.width: 16
            icon.height: 16
            // Fusion draws a highlighted button's icon in brightText (white),
            // which vanishes on the light theme's button: match the text
            icon.color: palette.buttonText
            highlighted: true
            onClicked: emptyState.app.startStop()
        }
        Button {
            visible: emptyState.which === "hidden"
            text: qsTr("Show all")
            onClicked: emptyState.traces.showAll()
        }
        Button {
            visible: emptyState.which === "signal"
            text: qsTr("Play test signal")
            icon.source: "qrc:/icons/play.svg"
            icon.width: 16
            icon.height: 16
            onClicked: emptyState.app.generator.play()
        }
    }
}
