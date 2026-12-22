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
// While Compare shows its difference, a last row gives A − B in dB, and
// its phase while a Phase plot is shown (D66, D76).
Rectangle {
    id: box

    property alias traces: readout.traces
    property list<int> types   // the readout's own notifies with `active`
    property alias pointsPerOctave: readout.pointsPerOctave
    property alias feet: readout.feet
    property var differenceTraces: []   // as `types`
    property real frequency: NaN
    readonly property var rows: readout.rows.concat(differenceReadout.rows)
    readonly property int rowCount: rows.length
    // refreshing while there is a crosshair; not `visible`, which waits
    // for the rows: that would be a binding loop
    readonly property bool wanted: !isNaN(frequency) && types.length > 0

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
        types: box.types
        frequency: isNaN(box.frequency) ? 1000 : box.frequency
        active: box.wanted
    }
    // the difference's magnitude, and its phase while a Phase plot shows
    // the phase difference (D76)
    CrosshairReadout {
        id: differenceReadout
        types: box.types.indexOf(FrequencyPlot.Phase) >= 0 ? [FrequencyPlot.Magnitude, FrequencyPlot.Phase]
                                                           : [FrequencyPlot.Magnitude]
        frequency: readout.frequency
        pointsPerOctave: readout.pointsPerOctave
        feet: readout.feet
        traces: box.differenceTraces
        active: box.wanted && box.differenceTraces.length > 0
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
