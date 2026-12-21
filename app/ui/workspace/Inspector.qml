// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The Inspector (DESIGN.md §5.7): the selected trace's settings. With
// several selected it shows the action bar's actions; with none, what to
// do.
Pane {
    id: inspector

    required property AppViewModel app
    readonly property TracesViewModel traces: app.traces

    signal requestManagePresets(int kind)
    readonly property TraceViewModel trace: traces.current

    function focusFirst() {
        flick.forceActiveFocus(Qt.TabFocusReason)
        flick.nextItemInFocusChain(true).forceActiveFocus(Qt.TabFocusReason)
    }

    padding: 0
    background: Rectangle {
        color: Theme.panel
    }
    Accessible.role: Accessible.Pane
    Accessible.name: qsTr("Inspector")

    // nothing selected
    Label {
        visible: inspector.traces.selectionCount === 0 || !inspector.trace.valid
        anchors.centerIn: parent
        width: parent.width - 40
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: Theme.textSecondary
        text: qsTr("Select a trace to see its settings.")
    }

    // several selected: the action bar's actions, with their names
    ColumnLayout {
        visible: inspector.traces.selectionCount >= 2
        anchors.fill: parent
        anchors.margins: 16
        spacing: 8
        Heading {
            text: qsTr("%n traces selected", "", inspector.traces.selectionCount)
        }
        Button {
            text: qsTr("Average")
            Layout.fillWidth: true
            onClicked: inspector.app.commands.trigger("measure.average")
        }
        Label {
            text: qsTr("Makes an Average trace of the selected traces.")
            color: Theme.textSecondary
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Button {
            text: qsTr("Compare")
            Layout.fillWidth: true
            onClicked: inspector.app.commands.trigger("measure.compare")
        }
        Label {
            text: qsTr("Shows two traces before and after a change, and their difference.")
            color: Theme.textSecondary
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Button {
            text: qsTr("Hide")
            Layout.fillWidth: true
            onClicked: inspector.app.commands.trigger("traces.hide")
        }
        Button {
            text: qsTr("Delete")
            Layout.fillWidth: true
            onClicked: inspector.app.commands.trigger("edit.delete")
        }
        Item {
            Layout.fillHeight: true
        }
    }

    // one selected
    ScrollView {
        id: scroll
        visible: inspector.traces.selectionCount === 1 && inspector.trace.valid
        anchors.fill: parent
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        Flickable {
            id: flick
            contentHeight: column.implicitHeight + 32
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: column
                x: 16
                y: 12
                width: scroll.availableWidth - 32
                spacing: 12

                // header: swatch, editable name, kind
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Rectangle {
                        Layout.preferredWidth: 14
                        Layout.preferredHeight: 14
                        radius: 7
                        color: inspector.trace.color
                    }
                    TextField {
                        id: nameField
                        text: inspector.trace.name
                        Layout.fillWidth: true
                        selectByMouse: true
                        Accessible.name: qsTr("Name")
                        onEditingFinished: {
                            if (text.trim() !== "" && text !== inspector.trace.name)
                                inspector.trace.name = text.trim()
                            else
                                text = Qt.binding(() => inspector.trace.name)
                        }
                    }
                    Label {
                        text: inspector.trace.kindLabel
                        color: Theme.textSecondary
                    }
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: Theme.grid
                }

                MeasurementInspector {
                    visible: inspector.trace.kind === TracesViewModel.Live
                    app: inspector.app
                    measurement: inspector.trace.measurement
                    Layout.fillWidth: true
                    onRequestManagePresets: (kind) => inspector.requestManagePresets(kind)
                }
                SnapshotInspector {
                    visible: inspector.trace.kind === TracesViewModel.Snapshot
                    app: inspector.app
                    snapshot: inspector.trace.snapshot
                    Layout.fillWidth: true
                }

                // Average and Difference: the inputs, read-only in v1
                ColumnLayout {
                    visible: inspector.trace.kind === TracesViewModel.Average
                             || inspector.trace.kind === TracesViewModel.Difference
                    Layout.fillWidth: true
                    spacing: 6
                    Heading {
                        text: qsTr("Inputs")
                    }
                    Repeater {
                        model: inspector.trace.inputs
                        Label {
                            required property string modelData
                            text: "· " + modelData
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }
                }

                // v1.1 trace types from .osm files
                Label {
                    visible: !inspector.trace.editable
                    text: qsTr("Editing this kind of trace comes in a later version. It is kept unchanged when you save.")
                    color: Theme.textSecondary
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
        }
    }
}
