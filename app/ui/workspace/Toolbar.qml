// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The toolbar (DESIGN.md §5.1), one 48 px row: Start/Stop, the test signal
// group, the layout picker, Store snapshot, Setup, Search and the panel
// toggles. Below 1180 px (1340 while the signal plays) the text buttons
// become icon buttons with tooltips; their accessible names stay.
ToolBar {
    id: toolbar

    required property AppViewModel app
    property bool tracesShown
    property bool inspectorShown
    signal toggleTraces
    signal toggleInspector
    signal requestManagePresets(int kind)

    // the signal group grows by about 160 px while it plays (§5.4)
    readonly property bool narrow: width < (app.generator.playing ? 1340 : 1180)

    implicitHeight: 48
    padding: 0
    leftPadding: 8
    rightPadding: 8

    function focusFirst() {
        startButton.forceActiveFocus(Qt.TabFocusReason)
    }
    function openSignalSettings() {
        signalGroup.openSettings()
    }

    background: Rectangle {
        color: Theme.panel
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: Theme.grid
        }
    }

    Accessible.role: Accessible.ToolBar
    Accessible.name: qsTr("Toolbar")

    RowLayout {
        anchors.fill: parent
        spacing: 8

        // 1. Start / Stop measuring
        Button {
            id: startButton
            readonly property bool measuring: toolbar.app.traces.measuring
            text: measuring ? qsTr("Stop") : qsTr("Start")
            icon.source: measuring ? "qrc:/icons/square.svg" : "qrc:/icons/play.svg"
            icon.width: 16
            icon.height: 16
            // Fusion draws a highlighted button's icon in brightText (white),
            // which vanishes on the light theme's button: match the text
            icon.color: palette.buttonText
            highlighted: true
            focusPolicy: Qt.TabFocus
            enabled: toolbar.app.traces.liveCount > 0
            Layout.preferredWidth: 92
            onClicked: toolbar.app.startStop()
            ToolTip.visible: hovered || visualFocus
            ToolTip.delay: 700
            ToolTip.text: enabled ? (measuring ? qsTr("Stop measuring (Space)") : qsTr("Start measuring (Space)"))
                                  : qsTr("Add a measurement first.")
            Accessible.description: ToolTip.text
        }
        Row {
            spacing: 6
            visible: toolbar.app.traces.measuring
            Layout.preferredWidth: toolbar.narrow ? 12 : implicitWidth
            Rectangle {
                id: pulse
                width: 8
                height: 8
                radius: 4
                color: Theme.good
                anchors.verticalCenter: parent.verticalCenter
                // 1 Hz, an opacity change rather than a flash; still when
                // the OS asks for reduced motion (§17.5)
                SequentialAnimation on opacity {
                    running: pulse.visible && !toolbar.app.appearance.reducedMotion
                    onRunningChanged: if (!running) pulse.opacity = 1
                    loops: Animation.Infinite
                    NumberAnimation { to: 0.3; duration: 500; easing.type: Easing.InOutQuad }
                    NumberAnimation { to: 1; duration: 500; easing.type: Easing.InOutQuad }
                }
            }
            Label {
                visible: !toolbar.narrow
                text: qsTr("Measuring")
                color: Theme.textSecondary
            }
        }

        ToolSeparator {}

        // 2. Test signal
        SignalGroup {
            id: signalGroup
            generator: toolbar.app.generator
            narrow: toolbar.narrow
            Layout.fillHeight: true
        }

        ToolSeparator {}

        // 3. Layout: the five built-in layouts, the saved layout presets,
        // then "Manage presets…" (§13)
        ComboBox {
            id: layoutPicker
            objectName: "layoutPicker"
            readonly property var builtIn: toolbar.app.layout.layoutNames
            readonly property var saved: toolbar.app.presets.layoutNames
            function shownIndex() {
                const preset = saved.indexOf(toolbar.app.layout.presetName)
                return preset >= 0 ? builtIn.length + preset : toolbar.app.layout.layout
            }
            model: builtIn.concat(saved).concat([qsTr("Manage presets…")])
            currentIndex: shownIndex()
            onActivated: (index) => {
                if (index < builtIn.length) {
                    toolbar.app.layout.layout = index
                    toolbar.app.layout.setPresetName("")
                } else if (index < builtIn.length + saved.length) {
                    toolbar.app.presets.loadLayout(saved[index - builtIn.length])
                } else {
                    toolbar.requestManagePresets(PresetsViewModel.Layout)
                }
                currentIndex = Qt.binding(() => shownIndex())
            }
            delegate: ItemDelegate {
                id: layoutItem
                required property int index
                required property string modelData
                width: ListView.view ? ListView.view.width : implicitWidth
                text: modelData
                highlighted: layoutPicker.highlightedIndex === index
                // a line above the saved presets and above Manage presets…
                Rectangle {
                    visible: layoutItem.index > 0 && (layoutItem.index === layoutPicker.builtIn.length
                                                      || layoutItem.index === layoutPicker.count - 1)
                    width: parent.width
                    height: 1
                    color: Theme.grid
                }
            }
            focusPolicy: Qt.TabFocus
            Layout.preferredWidth: toolbar.narrow ? 150 : 170
            ToolTip.visible: hovered || visualFocus
            ToolTip.delay: 700
            ToolTip.text: qsTr("Layout (Ctrl+1 to Ctrl+5)")
            Accessible.name: qsTr("Layout")
            Accessible.description: ToolTip.text
        }

        Item {
            Layout.fillWidth: true
        }

        // 4. Store snapshot, with "Stored 'Main L 21:14'" for a moment
        IconButton {
            id: storeButton
            property string feedback
            iconName: feedback !== "" ? "check" : "camera"
            text: toolbar.narrow ? "" : (feedback !== "" ? feedback : qsTr("Store snapshot"))
            tip: feedback !== "" ? feedback : qsTr("Store snapshot (S). Shift+S stores every live measurement.")
            enabled: toolbar.app.traces.liveCount > 0
            focusPolicy: Qt.TabFocus
            Layout.maximumWidth: 260
            onClicked: toolbar.app.commands.trigger("measure.store")
            Accessible.name: qsTr("Store snapshot")

            property int storedCount: 0
            Connections {
                target: toolbar.app.traces
                function onSnapshotStored(row, name) {
                    storeButton.storedCount++
                    storeButton.feedback = storeButton.storedCount > 1
                            ? qsTr("Stored %n snapshots", "", storeButton.storedCount)
                            : qsTr("Stored '%1'").arg(name)
                    feedbackTimer.restart()
                }
            }
            Timer {
                id: feedbackTimer
                interval: 2500
                onTriggered: {
                    storeButton.feedback = ""
                    storeButton.storedCount = 0
                }
            }
        }

        // 5. Setup
        IconButton {
            iconName: "sliders-horizontal"
            text: toolbar.narrow ? "" : qsTr("Setup")
            tip: qsTr("Open the Setup assistant")
            focusPolicy: Qt.TabFocus
            onClicked: toolbar.app.commands.trigger("measure.setup")
            Accessible.name: qsTr("Setup")
        }

        // 6. Search
        IconButton {
            iconName: "search"
            text: toolbar.width < 1360 ? "" : qsTr("Search") + "   " + toolbar.app.commands.shortcutText("app.palette")
            tip: qsTr("Search commands (%1)").arg(toolbar.app.commands.shortcutText("app.palette"))
            focusPolicy: Qt.TabFocus
            onClicked: toolbar.app.commands.trigger("app.palette")
            Accessible.name: qsTr("Search")
        }

        ToolSeparator {}

        // 7. Panel toggles
        IconButton {
            iconName: "panel-left"
            checkable: true
            checked: toolbar.tracesShown
            tip: (toolbar.tracesShown ? qsTr("Hide the Traces panel") : qsTr("Show the Traces panel"))
                 + " (" + toolbar.app.commands.shortcutText("view.tracesPanel") + ")"
            focusPolicy: Qt.TabFocus
            onClicked: toolbar.toggleTraces()
            Accessible.name: qsTr("Traces panel")
        }
        IconButton {
            iconName: "panel-right"
            checkable: true
            checked: toolbar.inspectorShown
            tip: (toolbar.inspectorShown ? qsTr("Hide the Inspector") : qsTr("Show the Inspector"))
                 + " (" + toolbar.app.commands.shortcutText("view.inspector") + ")"
            focusPolicy: Qt.TabFocus
            onClicked: toolbar.toggleInspector()
            Accessible.name: qsTr("Inspector")
        }
    }
}
