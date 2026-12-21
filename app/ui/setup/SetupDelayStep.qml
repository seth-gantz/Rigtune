// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Charts
import App.ViewModels
import App.Ui

// Step ④: the delay (DESIGN.md §6.4): the measurement's estimated delay,
// read as D reads it in the workspace, with a small impulse plot, the
// distance at 343 m/s, and whether the peak is clear. The plot shows the
// measurement's impulse as it is: once a clear peak's delay is applied, the
// peak moves to 0 ms, which is where "▲ peak" marks it.
FocusScope {
    id: step

    required property SetupViewModel setup

    ColumnLayout {
        anchors.fill: parent
        spacing: 14

        Label {
            text: qsTr("Finding the delay between the reference and the mic…")
            font.pixelSize: Theme.bodySize + 6
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        TimePlotView {
            id: impulse
            type: TimePlot.Impulse
            traces: step.setup.impulseTrace ? [step.setup.impulseTrace] : []
            Layout.fillWidth: true
            Layout.preferredHeight: 180
            // up to 50 ms, where a speaker's delay is (§6.4), and 0 ms,
            // where the peak moves once the delay is applied
            timeRange: [-5, 50]

            // beside the peak, at the top of the plot area (§6.4)
            Label {
                objectName: "setupPeakMarker"
                visible: step.setup.clearPeak
                text: "\u25B2 " + qsTr("peak")
                color: Theme.textSecondary
                font.pixelSize: Theme.axisLabelSize
                y: 2
                x: {
                    // read the range, so the marker follows it
                    const span = impulse.timeAxis.max - impulse.timeAxis.min
                    return span > 0 ? impulse.timeAxis.toPosition(0, parent.width) + 4 : 0
                }
            }
        }

        RowLayout {
            spacing: 16
            Layout.fillWidth: true
            Label {
                text: qsTr("Delay")
                color: Theme.textSecondary
            }
            Label {
                objectName: "setupDelayValue"
                text: step.setup.finding && step.setup.delayText === "" ? "…" : step.setup.delayText
                font.pixelSize: Theme.bodySize + 4
                font.weight: Font.DemiBold
                font.features: { "tnum": 1 }
            }
            Label {
                text: step.setup.distanceText
                color: Theme.textSecondary
            }
            Item {
                Layout.fillWidth: true
            }
            RowLayout {
                visible: step.setup.clearPeak
                spacing: 4
                Icon {
                    iconName: "circle-check"
                    color: Theme.good
                    size: 18
                }
                Label {
                    text: qsTr("Clear peak")
                    color: Theme.good
                }
            }
        }

        RowLayout {
            visible: step.setup.delayMessage !== ""
            spacing: 6
            Layout.fillWidth: true
            Icon {
                iconName: "triangle-alert"
                color: Theme.warningText
                size: 18
            }
            Label {
                text: step.setup.delayMessage
                wrapMode: Text.Wrap
                Layout.fillWidth: true
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Button {
                focus: true
                text: qsTr("Find again")
                enabled: !step.setup.finding
                onClicked: step.setup.findAgain()
            }
            BusyIndicator {
                visible: step.setup.finding
                running: visible
                Layout.preferredWidth: 24
                Layout.preferredHeight: 24
            }
            Item {
                Layout.fillWidth: true
            }
            Label {
                text: qsTr("The delay is applied to the measurement automatically.")
                color: Theme.textSecondary
            }
        }
        Item {
            Layout.fillHeight: true
        }
    }
}
