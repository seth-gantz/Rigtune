// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Charts
import App.Ui

// The crosshair readout box (DESIGN.md §5.5): the frequency with its period
// and wavelength, then one row per visible trace with its value in every
// frequency plot of the stack, in tabular figures so they do not jitter.
// While Compare shows its difference, a last row gives A − B in dB (D66).
Rectangle {
    id: box

    property alias traces: readout.traces
    property alias types: readout.types
    property alias pointsPerOctave: readout.pointsPerOctave
    property alias feet: readout.feet
    property alias differenceTraces: differenceReadout.traces
    property real frequency: NaN
    readonly property var rows: readout.rows.concat(differenceReadout.rows)
    readonly property int rowCount: rows.length

    implicitWidth: column.implicitWidth + 20
    implicitHeight: column.implicitHeight + 14
    width: implicitWidth
    height: implicitHeight
    radius: 4
    color: Qt.alpha(Theme.panel, 0.94)
    border.color: Theme.grid

    Accessible.role: Accessible.StaticText
    Accessible.name: readout.frequencyText + ", " + box.rows.map(r => r.name + " " + r.values.join(" ")).join(", ")

    CrosshairReadout {
        id: readout
        frequency: isNaN(box.frequency) ? 1000 : box.frequency
        active: box.visible
    }
    // magnitude only: the difference's phase waits for open question 20
    CrosshairReadout {
        id: differenceReadout
        types: [FrequencyPlot.Magnitude]
        frequency: readout.frequency
        pointsPerOctave: readout.pointsPerOctave
        feet: readout.feet
        active: box.visible && traces.length > 0
    }

    ColumnLayout {
        id: column
        x: 10
        y: 7
        spacing: 3

        Label {
            text: readout.frequencyText
            font.weight: Font.DemiBold
            font.pixelSize: Theme.readoutSize
            font.features: { "tnum": 1 }
        }
        Label {
            text: readout.periodText + " · " + readout.wavelengthText
            color: Theme.textSecondary
            font.pixelSize: Theme.headingSize
            font.features: { "tnum": 1 }
        }
        Repeater {
            model: box.rows
            RowLayout {
                id: readoutRow
                required property var modelData
                spacing: 6
                Rectangle {
                    Layout.preferredWidth: 10
                    Layout.preferredHeight: 10
                    radius: 5
                    color: Qt.alpha(readoutRow.modelData.color, 1)
                    Layout.alignment: Qt.AlignVCenter
                }
                Label {
                    text: readoutRow.modelData.name
                    elide: Text.ElideRight
                    Layout.maximumWidth: 140
                    font.pixelSize: Theme.headingSize + 1
                }
                Repeater {
                    model: readoutRow.modelData.values
                    Label {
                        required property string modelData
                        text: modelData
                        horizontalAlignment: Text.AlignRight
                        Layout.minimumWidth: 58
                        font.pixelSize: Theme.headingSize + 1
                        font.features: { "tnum": 1 }
                    }
                }
            }
        }
    }
}
