// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The toolbar's test signal group (DESIGN.md §5.1). Stopped: the signal
// type, its settings, the level and Play. Playing: the whole group turns
// amber with dark text and says "PINK NOISE PLAYING", with a large STOP
// SIGNAL button, so the change never rests on colour alone.
Rectangle {
    id: group

    required property GeneratorViewModel generator
    property bool narrow: false
    readonly property bool playing: generator.playing
    readonly property color textColor: playing ? "#1a1a1a" : Theme.textPrimary

    function openSettings() {
        settings.open()
    }

    implicitWidth: row.implicitWidth + 16
    implicitHeight: 40
    radius: 4
    color: playing ? Theme.warning : "transparent"

    Accessible.role: Accessible.Grouping
    Accessible.name: playing ? generator.playingText + " " + generator.levelText : qsTr("Test signal")

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        spacing: 6

        Icon {
            visible: group.playing
            iconName: "audio-waveform"
            size: 18
            color: group.textColor
            Layout.alignment: Qt.AlignVCenter
        }
        Label {
            visible: group.playing
            text: group.generator.playingText
            color: group.textColor
            font.weight: Font.Bold
            Layout.alignment: Qt.AlignVCenter
        }

        Label {
            visible: !group.playing && !group.narrow
            text: qsTr("Test signal")
            color: Theme.textSecondary
        }
        ComboBox {
            id: typePicker
            visible: !group.playing
            model: group.generator.typeNames
            currentIndex: group.generator.type
            focusPolicy: Qt.TabFocus
            onActivated: (index) => group.generator.type = index
            Layout.preferredWidth: group.narrow ? 120 : 140
            Accessible.name: qsTr("Test signal")
            delegate: ItemDelegate {
                id: typeItem
                required property int index
                required property string modelData
                width: ListView.view ? ListView.view.width : implicitWidth
                highlighted: typePicker.highlightedIndex === index
                // "More signals" heads the less used types
                contentItem: Column {
                    spacing: 4
                    Label {
                        visible: typeItem.index === group.generator.moreTypesFrom
                        text: qsTr("More signals")
                        font.pixelSize: Theme.headingSize
                        font.capitalization: Font.AllUppercase
                        color: Theme.textSecondary
                    }
                    Label {
                        text: typeItem.modelData
                        color: typeItem.highlighted ? typeItem.palette.highlightedText : typeItem.palette.text
                    }
                }
            }
        }
        IconButton {
            visible: !group.playing
            iconName: "ellipsis"
            tip: qsTr("Signal settings")
            onClicked: settings.open()
        }

        // the level: a ceiling for the signal's peaks (D43)
        SpinBox {
            id: levelBox
            from: -60
            to: 0
            stepSize: 1
            editable: true
            value: Math.round(group.generator.level)
            focusPolicy: Qt.TabFocus
            onValueModified: group.generator.level = value
            Layout.preferredWidth: 104
            textFromValue: (value) => (value < 0 ? "\u2212" + (-value) : value) + " dBFS"
            valueFromText: (text) => parseInt(text.replace("\u2212", "-").replace(/[^0-9-]/g, ""))
            validator: RegularExpressionValidator {
                regularExpression: /[-−]?\d{0,2}( ?dBFS)?/
            }
            ToolTip.visible: hovered || activeFocus
            ToolTip.delay: 700
            ToolTip.text: qsTr("Peaks reach this level. Pink noise averages about 16 dB lower.")
            Accessible.name: qsTr("Test signal level")
            Accessible.description: ToolTip.text
        }
        Slider {
            from: -60
            to: 0
            stepSize: 1
            snapMode: Slider.SnapAlways
            value: group.generator.level
            focusPolicy: Qt.TabFocus
            onMoved: group.generator.level = value
            Layout.preferredWidth: group.narrow ? 80 : 110
            Accessible.name: qsTr("Test signal level")
        }

        Button {
            id: playButton
            text: group.playing ? qsTr("STOP SIGNAL") : qsTr("Play")
            icon.source: group.playing ? "qrc:/icons/square.svg" : "qrc:/icons/play.svg"
            icon.width: 16
            icon.height: 16
            icon.color: group.textColor
            focusPolicy: Qt.TabFocus
            font.weight: group.playing ? Font.Bold : Font.Normal
            Layout.preferredWidth: group.playing ? 132 : 84
            Layout.preferredHeight: 36
            onClicked: group.generator.toggle()
            palette.button: group.playing ? "#ffffff" : group.palette.button
            palette.buttonText: group.playing ? "#1a1a1a" : group.palette.buttonText
            ToolTip.visible: hovered || visualFocus
            ToolTip.delay: 700
            ToolTip.text: group.playing ? qsTr("Stop the test signal (G)") : qsTr("Play the test signal (G)")
            Accessible.description: ToolTip.text
        }
    }

    SignalSettings {
        id: settings
        generator: group.generator
        y: group.height + 4
    }
}
