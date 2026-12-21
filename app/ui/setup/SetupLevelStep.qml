// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// Step ③: the level check (DESIGN.md §6.3). Two seconds of room noise
// with the signal off, then the signal fades in from −60 to −40 dBFS; each
// row says in words, with an icon, whether its level is right. "Measure
// only" shows the mic and the room level, and offers Calibrate SPL.
FocusScope {
    id: step

    required property SetupViewModel setup
    required property AppViewModel app
    readonly property GeneratorViewModel generator: setup.generator
    readonly property bool tune: setup.mode === SetupViewModel.TuneSystem

    function meterFraction(level) {
        return isFinite(level) ? Math.max(0, Math.min(1, (level + 60) / 60)) : 0
    }

    component Verdict: RowLayout {
        id: verdict
        property int status: -1
        property string message
        // what the row shows, for the Setup flow test
        readonly property alias shownText: messageLabel.text
        readonly property var look: {
            switch (status) {
            case SetupViewModel.Good: return ["circle-check", Theme.good]
            case SetupViewModel.Warning: return ["triangle-alert", Theme.warningText]
            case SetupViewModel.Error: return ["circle-x", Theme.critical]
            }
            return ["", Theme.textSecondary]
        }
        spacing: 6
        Icon {
            visible: verdict.look[0] !== ""
            iconName: verdict.look[0]
            color: verdict.look[1]
            size: 18
            Layout.alignment: Qt.AlignTop
        }
        Label {
            id: messageLabel
            text: verdict.message
            color: verdict.status < 0 ? Theme.textSecondary : Theme.textPrimary
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 16

        Label {
            text: step.tune ? qsTr("Let's check the levels.") : qsTr("Let's check the mic level.")
            font.pixelSize: Theme.bodySize + 6
            font.weight: Font.DemiBold
        }

        // Test signal  Pink noise   −40 dBFS  ━━●━━━━  [Quieter −3 dB] [Louder +3 dB]
        RowLayout {
            visible: step.tune
            spacing: 10
            Layout.fillWidth: true
            Label {
                text: qsTr("Test signal")
                color: Theme.textSecondary
                Layout.preferredWidth: 90
            }
            Label {
                text: step.generator.typeName
            }
            Label {
                text: step.generator.levelText
                font.features: { "tnum": 1 }
                Layout.preferredWidth: 80
                horizontalAlignment: Text.AlignRight
            }
            Slider {
                from: -60
                to: 0
                stepSize: 1
                snapMode: Slider.SnapAlways
                value: step.generator.level
                onMoved: step.generator.level = value
                Layout.fillWidth: true
                Accessible.name: qsTr("Test signal level")
                ToolTip.visible: hovered
                ToolTip.delay: 700
                ToolTip.text: qsTr("Peaks reach this level. Pink noise averages about 16 dB lower.")
            }
            Button {
                id: quieter
                objectName: "setupQuieter"
                focus: true
                text: qsTr("Quieter \u22123 dB")
                onClicked: step.generator.quieter()
            }
            Button {
                objectName: "setupLouder"
                text: qsTr("Louder +3 dB")
                onClicked: step.generator.louder()
            }
        }

        GridLayout {
            columns: 3
            columnSpacing: 12
            rowSpacing: 12
            Layout.fillWidth: true

            Label {
                text: qsTr("Mic")
                color: Theme.textSecondary
                Layout.preferredWidth: 90
            }
            LevelMeter {
                barWidth: 140
                fraction: step.meterFraction(step.setup.micPeak)
                clipped: step.setup.micStatus === SetupViewModel.Error && step.setup.micPeak >= -0.1
                valueText: step.setup.micLevelText
                valueWidth: 76
                Accessible.name: qsTr("Mic level %1").arg(step.setup.micLevelText)
            }
            Verdict {
                objectName: "setupMicVerdict"
                status: step.setup.micStatus
                message: step.setup.micMessage
                Layout.fillWidth: true
            }

            Label {
                visible: step.tune && !step.setup.internalReference
                text: qsTr("Reference")
                color: Theme.textSecondary
            }
            LevelMeter {
                visible: step.tune && !step.setup.internalReference
                barWidth: 140
                fraction: step.meterFraction(step.setup.referencePeak)
                clipped: step.setup.referenceStatus === SetupViewModel.Error && step.setup.referencePeak >= -0.1
                valueText: step.setup.referenceLevelText
                valueWidth: 76
                Accessible.name: qsTr("Reference level %1").arg(step.setup.referenceLevelText)
            }
            Verdict {
                objectName: "setupReferenceVerdict"
                visible: step.tune && !step.setup.internalReference
                status: step.setup.referenceStatus
                message: step.setup.referenceMessage
                Layout.fillWidth: true
            }
        }

        // Listening… / Room noise (measured before the signal started)
        RowLayout {
            spacing: 8
            BusyIndicator {
                visible: step.setup.listening
                running: visible
                Layout.preferredWidth: 24
                Layout.preferredHeight: 24
            }
            Label {
                text: step.setup.listening
                      ? qsTr("Listening to the room… keep it quiet for 2 seconds.")
                      : step.tune ? qsTr("Room noise (measured before the signal started): %1").arg(step.setup.roomNoiseText)
                                  : qsTr("Room level: %1").arg(step.setup.roomNoiseText)
                color: Theme.textSecondary
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }

        Button {
            visible: !step.tune
            text: qsTr("Calibrate SPL…")
            enabled: step.app.commands.isEnabled("measure.calibrate")
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Comes in a later version.")
        }

        Item {
            Layout.fillHeight: true
        }
    }
}
