// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The wavelength calculator (DESIGN.md §11), from Help or the palette:
// type any of the four and the others follow, at 343 m/s, in the length
// unit Preferences sets.
AppDialog {
    id: dialog

    required property AppViewModel app

    title: qsTr("Wavelength calculator")
    width: 380
    standardButtons: Dialog.Close

    WavelengthViewModel {
        id: calculator
        feet: !dialog.app.appearance.metricUnits
    }

    // each row: [name, its value, setter, unit, accessible name]
    readonly property var rows: [
        [qsTr("Frequency"), calculator.frequency, (v) => calculator.frequency = v, qsTr("Hz"),
         qsTr("Frequency in hertz")],
        [qsTr("Period"), calculator.period, (v) => calculator.period = v, qsTr("ms"),
         qsTr("Period in milliseconds")],
        [qsTr("Wavelength"), calculator.wavelength, (v) => calculator.wavelength = v, calculator.lengthUnit,
         calculator.feet ? qsTr("Wavelength in feet") : qsTr("Wavelength in metres")],
        [qsTr("Half wavelength"), calculator.halfWavelength, (v) => calculator.halfWavelength = v,
         calculator.lengthUnit, calculator.feet ? qsTr("Half wavelength in feet") : qsTr("Half wavelength in metres")]
    ]

    ColumnLayout {
        width: parent.width
        spacing: 10

        GridLayout {
            columns: 3
            columnSpacing: 10
            rowSpacing: 8
            Layout.fillWidth: true

            Repeater {
                model: dialog.rows.length
                delegate: Label {
                    required property int index
                    text: dialog.rows[index][0]
                    Layout.row: index
                    Layout.column: 0
                }
            }
            Repeater {
                model: dialog.rows.length
                delegate: TextField {
                    id: field
                    required property int index
                    readonly property var row: dialog.rows[index]
                    objectName: "wavelengthField" + index
                    Layout.row: index
                    Layout.column: 1
                    Layout.fillWidth: true
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                    Accessible.name: row[4]
                    // the field being typed in keeps its text; the others follow
                    readonly property string shown: calculator.number(row[1])
                    onShownChanged: if (!activeFocus) text = shown
                    Component.onCompleted: text = shown
                    onTextEdited: {
                        const value = calculator.parse(text)
                        if (value > 0)
                            row[2](value)
                    }
                    onEditingFinished: text = shown
                }
            }
            Repeater {
                model: dialog.rows.length
                delegate: Label {
                    required property int index
                    text: dialog.rows[index][3]
                    color: Theme.textSecondary
                    Layout.row: index
                    Layout.column: 2
                }
            }
        }
        Label {
            text: qsTr("Speed of sound 343 m/s (about 20 °C).")
            color: Theme.textSecondary
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
    }
}
