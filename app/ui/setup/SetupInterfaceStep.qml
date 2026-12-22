// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// Step ①: interface and sample rate (DESIGN.md §6.1). The list fills in as
// devices are found.
FocusScope {
    id: step

    required property SetupViewModel setup
    readonly property bool tune: setup.mode === SetupViewModel.TuneSystem

    ColumnLayout {
        anchors.fill: parent
        spacing: 16

        Label {
            text: qsTr("Which audio interface are you using?")
            font.pixelSize: Theme.bodySize + 6
            font.weight: Font.DemiBold
        }

        GridLayout {
            columns: 3
            columnSpacing: 12
            rowSpacing: 10
            Layout.fillWidth: true

            Label {
                text: qsTr("Use a saved setup")
            }
            ComboBox {
                id: presets
                focus: true
                model: [qsTr("— none —")].concat(step.setup.presetNames)
                currentIndex: 0
                enabled: step.setup.presetNames.length > 0
                onActivated: (index) => {
                    if (index > 0)
                        step.setup.applyPreset(step.setup.presetNames[index - 1])
                }
                Layout.preferredWidth: 280
                Accessible.name: qsTr("Use a saved setup")
                ToolTip.visible: hovered
                ToolTip.delay: 700
                ToolTip.text: qsTr("Picking one fills in every step.")
                KeyNavigation.tab: modeBox
            }
            Item {
                Layout.fillWidth: true
            }

            Label {
                text: qsTr("Purpose")
            }
            ComboBox {
                id: modeBox
                model: [qsTr("Tune a sound system"), qsTr("Measure level and spectrum only")]
                currentIndex: step.setup.mode
                onActivated: (index) => step.setup.mode = index
                Layout.preferredWidth: 280
                Accessible.name: qsTr("What do you want to do?")
                KeyNavigation.tab: driverChoice.visible ? driverChoice : device
            }
            Item {
                Layout.fillWidth: true
            }

            // only with inputs from two backends or more (WASAPI and ASIO);
            // the ASIO Compatible logo beside it in builds with ASIO (D80)
            Label {
                text: qsTr("Driver")
                visible: driverChoice.visible
            }
            ComboBox {
                id: driverChoice
                objectName: "setupDriver"
                visible: step.setup.drivers.length > 1
                model: step.setup.driverNames
                currentIndex: step.setup.drivers.indexOf(step.setup.driver)
                onActivated: (index) => step.setup.driver = step.setup.drivers[index]
                Layout.preferredWidth: 280
                Accessible.name: qsTr("Driver")
                KeyNavigation.tab: device
            }
            AsioLogo {
                visible: driverChoice.visible
                shown: step.setup.asioLogo
            }

            Label {
                text: qsTr("Interface")
            }
            ComboBox {
                id: device
                objectName: "setupDevice"
                model: step.setup.driverDevices
                textRole: "name"
                valueRole: "deviceId"
                currentIndex: step.setup.driverDevices.findIndex(entry => entry.deviceId === step.setup.deviceId)
                displayText: step.setup.inputDevices.count === 0
                             ? (step.setup.searching ? qsTr("Looking for audio interfaces…") : qsTr("No interface found"))
                             : currentText
                onActivated: step.setup.deviceId = currentValue
                Layout.preferredWidth: 280
                Accessible.name: qsTr("Interface")
                KeyNavigation.tab: step.tune ? outputDevice : rate
            }
            Label {
                text: step.setup.deviceSummary
                color: Theme.textSecondary
            }

            Label {
                visible: step.tune
                text: qsTr("Test signal to")
            }
            ComboBox {
                id: outputDevice
                visible: step.tune
                // "Same interface", then every output device
                model: [qsTr("Same interface")].concat(outputNames)
                readonly property var outputNames: {
                    const names = []
                    for (let i = 0; i < step.setup.outputDevices.count; ++i)
                        names.push(step.setup.outputDevices.nameOf(step.setup.outputDevices.idAt(i)))
                    return names
                }
                currentIndex: step.setup.outputDeviceId === "" ? 0 : step.setup.outputDevices.indexOf(step.setup.outputDeviceId) + 1
                onActivated: (index) => step.setup.outputDeviceId = index === 0 ? "" : step.setup.outputDevices.idAt(index - 1)
                Layout.preferredWidth: 280
                Accessible.name: qsTr("Test signal to")
                KeyNavigation.tab: rate
            }
            Item {
                visible: step.tune
                Layout.fillWidth: true
            }

            Label {
                text: qsTr("Sample rate")
            }
            ComboBox {
                id: rate
                model: step.setup.sampleRates
                textRole: "text"
                valueRole: "rate"
                enabled: step.setup.canSetSampleRate
                currentIndex: step.setup.sampleRates.findIndex(r => r.rate === step.setup.sampleRate)
                onActivated: step.setup.sampleRate = currentValue
                Layout.preferredWidth: 280
                Accessible.name: qsTr("Sample rate")
            }
            Item {
                Layout.fillWidth: true
            }
            Item {
                visible: !step.setup.canSetSampleRate && step.setup.sampleRates.length > 0
                Layout.preferredWidth: 1
                Layout.preferredHeight: 1
            }
            Label {
                visible: !step.setup.canSetSampleRate && step.setup.sampleRates.length > 0
                text: Qt.platform.os === "windows"
                      ? qsTr("Windows sets this rate. Change it in Sound settings, or use ASIO.")
                      : qsTr("The interface sets this rate. Change it in its own settings.")
                color: Theme.textSecondary
                wrapMode: Text.Wrap
                Layout.columnSpan: 2
                Layout.fillWidth: true
            }

            Label {
                text: qsTr("Buffer size")
            }
            Label {
                text: step.setup.bufferText !== "" ? step.setup.bufferText : qsTr("Shown once the interface is open")
                color: step.setup.bufferText !== "" ? Theme.textPrimary : Theme.textSecondary
                Layout.columnSpan: 2
            }
        }

        RowLayout {
            spacing: 8
            Layout.fillWidth: true
            Icon {
                iconName: "info"
                color: Theme.accent
                size: 18
            }
            Label {
                text: qsTr("48 kHz is a good choice for live sound. Higher rates use more processor time.")
                color: Theme.textSecondary
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }
        Item {
            Layout.fillHeight: true
        }
    }
}
