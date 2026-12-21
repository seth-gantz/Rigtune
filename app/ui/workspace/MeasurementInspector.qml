// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// A live measurement in the Inspector (DESIGN.md §5.7): the Basic section,
// always open, and Advanced, whose open state is remembered.
ColumnLayout {
    id: form

    required property AppViewModel app
    required property MeasurementSettingsViewModel measurement
    readonly property MeasurementSettingsViewModel m: measurement

    signal requestManagePresets(int kind)

    spacing: 10

    function meterFraction(level) {
        return isFinite(level) ? Math.max(0, Math.min(1, (level + 60) / 60)) : 0
    }
    function levelText(level) {
        return isFinite(level) ? (level < -0.5 ? "\u2212" : "") + Math.abs(Math.round(level)) : "\u2212\u221e"
    }

    // ---- Inputs
    Heading {
        text: qsTr("Inputs")
    }
    GridLayout {
        columns: 2
        columnSpacing: 8
        rowSpacing: 6
        Layout.fillWidth: true

        FormLabel {
            text: qsTr("Interface")
        }
        ComboBox {
            model: form.app.inputs
            textRole: "name"
            valueRole: "deviceId"
            currentIndex: form.app.inputs.indexOf(form.m.deviceId)
            onActivated: form.m.deviceId = currentValue
            Layout.fillWidth: true
            Accessible.name: qsTr("Interface")
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: qsTr("The audio interface this measurement reads.")
        }

        FormLabel {
            text: qsTr("Mic")
        }
        RowLayout {
            Layout.fillWidth: true
            ComboBox {
                model: form.m.inputNames
                currentIndex: form.m.micChannel
                onActivated: (index) => form.m.micChannel = index
                Layout.fillWidth: true
                Accessible.name: qsTr("Mic input")
            }
            LevelMeter {
                barWidth: 30
                valueWidth: 30
                fraction: form.meterFraction(form.m.micLevel)
                valueText: form.levelText(form.m.micLevel)
                Accessible.name: qsTr("Mic level %1 dBFS").arg(valueText)
            }
        }

        FormLabel {
            text: qsTr("Reference")
        }
        RowLayout {
            Layout.fillWidth: true
            ComboBox {
                model: form.m.referenceOptions
                currentIndex: form.m.referenceIndex
                onActivated: (index) => form.m.referenceIndex = index
                Layout.fillWidth: true
                Accessible.name: qsTr("Reference input")
                ToolTip.visible: hovered
                ToolTip.delay: 700
                ToolTip.text: qsTr("The input that carries the test signal, for transfer function measurements.")
            }
            LevelMeter {
                visible: !form.m.rtaOnly
                barWidth: 30
                valueWidth: 30
                fraction: form.meterFraction(form.m.referenceLevel)
                valueText: form.levelText(form.m.referenceLevel)
                Accessible.name: qsTr("Reference level %1 dBFS").arg(valueText)
            }
        }

        FormLabel {
            text: qsTr("Calibration")
        }
        RowLayout {
            Layout.fillWidth: true
            Button {
                text: qsTr("Load file…")
                onClicked: calibrationDialog.open()
            }
            CheckBox {
                text: qsTr("Use")
                enabled: form.m.calibrationLoaded
                checked: form.m.useCalibration
                onToggled: form.m.useCalibration = checked
            }
        }
    }

    // ---- Resolution
    Heading {
        text: qsTr("Resolution")
    }
    ColumnLayout {
        spacing: 0
        Layout.fillWidth: true
        ButtonGroup {
            id: resolutionGroup
        }
        Flow {
            Layout.fillWidth: true
            spacing: 4
            Repeater {
                model: [qsTr("Fast"), qsTr("Balanced"), qsTr("Detailed")]
                RadioButton {
                    required property int index
                    required property string modelData
                    text: modelData
                    checked: form.m.resolution === index
                    ButtonGroup.group: resolutionGroup
                    onClicked: form.m.resolution = index
                    ToolTip.visible: hovered
                    ToolTip.delay: 700
                    ToolTip.text: qsTr("Higher resolution shows more detail in the low frequencies, but reacts more slowly and uses more processor time.")
                }
            }
        }
        RadioButton {
            visible: form.m.resolution === MeasurementSettingsViewModel.CustomResolution
            checked: visible
            text: form.m.customResolutionText
            ButtonGroup.group: resolutionGroup
        }
        Label {
            text: form.m.resolutionText
            color: Theme.textSecondary
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
    }

    GridLayout {
        columns: 2
        columnSpacing: 8
        rowSpacing: 6
        Layout.fillWidth: true

        FormLabel {
            text: qsTr("Averaging")
        }
        ComboBox {
            model: form.m.averagingNames
            currentIndex: form.m.averaging
            onActivated: (index) => form.m.averaging = index
            Layout.fillWidth: true
            Accessible.name: qsTr("Averaging")
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: form.m.averagingTip
        }

        FormLabel {
            text: qsTr("Smoothing")
        }
        ComboBox {
            model: form.app.layout.smoothingNames
            currentIndex: form.app.layout.smoothing
            onActivated: (index) => form.app.layout.smoothing = index
            Layout.fillWidth: true
            Accessible.name: qsTr("Smoothing")
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: qsTr("The same setting as the plot stack's: it applies to every frequency plot.")
        }

        FormLabel {
            text: qsTr("Delay")
        }
        Label {
            text: form.m.delayText
            font.features: { "tnum": 1 }
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Item {
            Layout.preferredWidth: 1
        }
        Button {
            text: qsTr("Find delay")
            enabled: !form.m.rtaOnly
            onClicked: form.m.findDelay()
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: qsTr("Reads the delay from the impulse peak and applies it (%1).")
                          .arg(form.app.commands.shortcutText("measure.findDelay"))
        }
    }
    Label {
        visible: form.m.findDelayMessage !== ""
        text: form.m.findDelayMessage
        color: Theme.warningText
        wrapMode: Text.Wrap
        Layout.fillWidth: true
    }

    // Analysis preset [Default ▾] (§13): the preset these settings and the
    // smoothing match, or Custom; its menu saves them too (D69)
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Label {
            text: qsTr("Analysis preset")
            color: Theme.textSecondary
        }
        Button {
            id: analysisButton
            objectName: "analysisPreset"
            readonly property string current: form.app.presets.currentAnalysis
            text: current !== "" ? current : qsTr("Custom")
            icon.source: "qrc:/icons/chevron-down.svg"
            icon.width: 16
            icon.height: 16
            LayoutMirroring.enabled: true   // the chevron after the name
            onClicked: analysisMenu.open()
            Layout.fillWidth: true
            Layout.minimumWidth: 60
            Accessible.role: Accessible.ButtonMenu
            Accessible.name: qsTr("Analysis preset: %1").arg(text)
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: qsTr("Resolution, window, averaging, input filter and smoothing, saved under a name.")

            Menu {
                id: analysisMenu
                objectName: "analysisPresetMenu"
                // under the button, right edges aligned: the Inspector is at
                // the window's right edge
                x: analysisButton.width - width
                y: analysisButton.height
                // as wide as its widest item (Fusion's menus are 200 px), at
                // most 360 px: long preset names elide
                width: Math.min(analysisMenu.widestItem() + leftPadding + rightPadding, 360)
                function widestItem(): real {
                    let widest = 200 - leftPadding - rightPadding
                    for (let i = 0; i < count; ++i) {
                        const item = itemAt(i)
                        if (item)
                            widest = Math.max(widest, item.implicitWidth)
                    }
                    return widest
                }
                Instantiator {
                    model: form.app.presets.analysisNames
                    delegate: MenuItem {
                        required property string modelData
                        text: modelData
                        checkable: true
                        checked: modelData === analysisButton.current
                        onTriggered: form.app.presets.loadAnalysis(modelData)
                    }
                    onObjectAdded: (index, object) => analysisMenu.insertItem(index, object)
                    onObjectRemoved: (index, object) => analysisMenu.removeItem(object)
                }
                MenuSeparator {}
                MenuItem {
                    objectName: "saveAnalysisPreset"
                    text: qsTr("Save as preset…")
                    onTriggered: form.app.commands.trigger("presets.saveAnalysis")
                }
                MenuItem {
                    objectName: "applyAnalysisToAll"
                    text: qsTr("Apply to all live measurements")
                    enabled: form.app.traces.liveCount > 1
                    onTriggered: form.app.presets.applyAnalysisToAll()
                }
                MenuItem {
                    text: qsTr("Manage presets…")
                    onTriggered: form.requestManagePresets(PresetsViewModel.Analysis)
                }
            }
        }
    }

    // ---- Advanced
    Button {
        id: advancedToggle
        flat: true
        text: qsTr("Advanced")
        icon.source: form.app.inspectorAdvancedOpen ? "qrc:/icons/chevron-down.svg" : "qrc:/icons/chevron-right.svg"
        icon.width: 16
        icon.height: 16
        onClicked: form.app.inspectorAdvancedOpen = !form.app.inspectorAdvancedOpen
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Advanced settings")
        Accessible.description: form.app.inspectorAdvancedOpen ? qsTr("expanded") : qsTr("collapsed")
    }
    GridLayout {
        visible: form.app.inspectorAdvancedOpen
        columns: 2
        columnSpacing: 8
        rowSpacing: 6
        Layout.fillWidth: true

        FormLabel {
            text: qsTr("Window")
        }
        ComboBox {
            model: form.m.windowNames
            currentIndex: form.m.window
            onActivated: (index) => form.m.window = index
            Layout.fillWidth: true
            Accessible.name: qsTr("Window")
        }

        FormLabel {
            text: qsTr("FFT size")
        }
        ComboBox {
            model: form.m.fftSizeNames
            currentIndex: form.m.fftSizeIndex
            onActivated: (index) => form.m.fftSizeIndex = index
            Layout.fillWidth: true
            Accessible.name: qsTr("FFT size")
        }

        FormLabel {
            text: qsTr("Averaging type")
        }
        RowLayout {
            Layout.fillWidth: true
            ComboBox {
                model: form.m.averagingTypeNames
                currentIndex: form.m.averagingType
                onActivated: (index) => form.m.averagingType = index
                Layout.fillWidth: true
                Accessible.name: qsTr("Averaging type")
            }
            ComboBox {
                visible: form.m.averagingType === 1
                model: form.m.lowPassNames
                currentIndex: form.m.lowPassIndex
                onActivated: (index) => form.m.lowPassIndex = index
                Layout.preferredWidth: 96
                Accessible.name: qsTr("Low-pass frequency")
            }
            SpinBox {
                visible: form.m.averagingType === 2
                from: 1
                to: 128
                value: form.m.fifoDepth
                editable: true
                onValueModified: form.m.fifoDepth = value
                Layout.preferredWidth: 96
                Accessible.name: qsTr("Average of the last N")
            }
        }

        FormLabel {
            text: qsTr("Delay")
        }
        RowLayout {
            Layout.fillWidth: true
            SpinBox {
                from: -100000
                to: 1000000
                editable: true
                value: form.m.delaySamples
                onValueModified: form.m.delaySamples = value
                Layout.fillWidth: true
                Accessible.name: qsTr("Delay in samples")
            }
            Label {
                text: qsTr("samples")
                color: Theme.textSecondary
            }
        }

        FormLabel {
            text: qsTr("Polarity")
        }
        CheckBox {
            text: qsTr("Invert")
            checked: form.m.polarity
            onToggled: form.m.polarity = checked
        }

        FormLabel {
            text: qsTr("Gain")
        }
        DecibelBox {
            decibels: form.m.gain
            onEdited: (decibels) => form.m.gain = decibels
            Layout.fillWidth: true
            Accessible.name: qsTr("Gain")
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: qsTr("Scales the measured input. Calibrate SPL… sets it.")
        }

        // OSM's "reference offset": scales the reference input (D68)
        FormLabel {
            text: qsTr("Reference gain")
        }
        DecibelBox {
            decibels: form.m.offset
            onEdited: (decibels) => form.m.offset = decibels
            Layout.fillWidth: true
            Accessible.name: qsTr("Reference gain")
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: qsTr("Scales the reference input.")
        }

        FormLabel {
            text: qsTr("Input filter")
        }
        ComboBox {
            model: form.m.inputFilterNames
            currentIndex: form.m.inputFilter
            onActivated: (index) => form.m.inputFilter = index
            Layout.fillWidth: true
            Accessible.name: qsTr("Input filter")
        }
    }
    Button {
        visible: form.app.inspectorAdvancedOpen
        text: qsTr("Reset averages") + "  " + form.app.commands.shortcutText("measure.reset")
        onClicked: form.m.resetAverages()
    }

    CalibrationFileDialog {
        id: calibrationDialog
        onAccepted: form.m.loadCalibration(selectedFile)
    }
}
