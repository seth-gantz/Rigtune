// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Charts
import App.Ui

// "Show values table" (DESIGN.md §5.2, §17.4): the plot's values at the
// 1/3-octave centres, one column per trace, refreshed once a second.
Rectangle {
    id: table

    property alias traces: tableModel.traces
    property alias type: tableModel.type
    property alias pointsPerOctave: tableModel.pointsPerOctave
    property alias active: tableModel.active
    signal closeRequested

    color: Qt.alpha(Theme.panel, 0.96)
    border.color: Theme.grid
    radius: 4

    Accessible.role: Accessible.Table
    Accessible.name: qsTr("Values table")

    ValuesTableModel {
        id: tableModel
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 4

        RowLayout {
            Layout.fillWidth: true
            Heading {
                text: qsTr("Values")
                Layout.fillWidth: true
            }
            IconButton {
                iconName: "x"
                tip: qsTr("Close the values table")
                implicitWidth: 24
                implicitHeight: 24
                onClicked: table.closeRequested()
            }
        }
        HorizontalHeaderView {
            id: header
            syncView: view
            clip: true
            Layout.fillWidth: true
            delegate: Label {
                required property string display
                text: display
                padding: 4
                elide: Text.ElideRight
                color: Theme.textSecondary
                font.pixelSize: Theme.headingSize
            }
        }
        TableView {
            id: view
            model: tableModel
            clip: true
            Layout.fillWidth: true
            Layout.fillHeight: true
            columnWidthProvider: (column) => column === 0 ? 76 : 88
            ScrollBar.vertical: ScrollBar {}
            delegate: Label {
                required property string display
                required property int column
                text: display
                padding: 4
                horizontalAlignment: column === 0 ? Text.AlignLeft : Text.AlignRight
                color: column === 0 ? Theme.textSecondary : Theme.textPrimary
                font.features: { "tnum": 1 }
            }
        }
    }
}
