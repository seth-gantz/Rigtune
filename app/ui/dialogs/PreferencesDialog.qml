// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// Preferences (DESIGN.md §16.3): one page with Appearance, Units, Session,
// Audio and Privacy. Changes apply at once.
AppDialog {
    id: preferences

    required property AppViewModel app

    width: 520
    padding: 24
    title: qsTr("Preferences")
    standardButtons: Dialog.Close

    GridLayout {
        width: parent.width
        columns: 2
        columnSpacing: 16
        rowSpacing: 10

        Heading {
            text: qsTr("Appearance")
            Layout.columnSpan: 2
        }
        Label {
            text: qsTr("Theme")
        }
        ComboBox {
            model: [qsTr("Dark"), qsTr("Light"), qsTr("Follow system")]
            currentIndex: preferences.app.appearance.theme
            onActivated: (index) => preferences.app.appearance.theme = index
            Layout.fillWidth: true
            Accessible.name: qsTr("Theme")
        }
        Label {
            text: qsTr("Interface size")
        }
        ComboBox {
            readonly property var sizes: [100, 125, 150, 175, 200]
            model: sizes.map(s => s + "%")
            currentIndex: Math.max(0, sizes.indexOf(preferences.app.appearance.interfaceScale))
            onActivated: (index) => preferences.app.appearance.interfaceScale = sizes[index]
            Layout.fillWidth: true
            Accessible.name: qsTr("Interface size")
        }
        Label {
            visible: preferences.app.appearance.restartNeeded
            text: qsTr("The new size applies the next time the app starts.")
            color: Theme.warningText
            wrapMode: Text.Wrap
            Layout.columnSpan: 2
            Layout.fillWidth: true
        }

        Heading {
            text: qsTr("Units")
            Layout.columnSpan: 2
            Layout.topMargin: 8
        }
        Label {
            text: qsTr("Distance")
        }
        ComboBox {
            model: [qsTr("Metres"), qsTr("Feet")]
            currentIndex: preferences.app.appearance.metricUnits ? 0 : 1
            onActivated: (index) => preferences.app.appearance.metricUnits = index === 0
            Layout.fillWidth: true
            Accessible.name: qsTr("Distance units")
        }

        Heading {
            text: qsTr("Session")
            Layout.columnSpan: 2
            Layout.topMargin: 8
        }
        CheckBox {
            text: qsTr("Autosave every 30 seconds")
            checked: preferences.app.session.autosave
            onToggled: preferences.app.session.autosave = checked
            Layout.columnSpan: 2
        }
        CheckBox {
            text: qsTr("Reopen the last session at start")
            checked: preferences.app.session.restoreLastSession
            onToggled: preferences.app.session.restoreLastSession = checked
            Layout.columnSpan: 2
        }

        Heading {
            text: qsTr("Audio")
            Layout.columnSpan: 2
            Layout.topMargin: 8
        }
        Label {
            text: qsTr("Backends")
        }
        RowLayout {
            spacing: 12
            Layout.fillWidth: true
            Label {
                objectName: "preferencesBackends"
                text: preferences.app.setup.driverNames.length > 0 ? preferences.app.setup.driverNames.join(", ")
                                                                   : qsTr("None found")
                color: Theme.textSecondary
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            // builds with ASIO, when it lists an interface (§16.3, D80)
            AsioLogo {
                shown: preferences.app.setup.asioLogo
            }
        }
        Label {
            text: qsTr("Format")
        }
        Label {
            text: preferences.app.status.formatText !== "" ? preferences.app.status.formatText : qsTr("Not measuring")
            color: Theme.textSecondary
            Layout.fillWidth: true
        }

        Heading {
            text: qsTr("Privacy")
            Layout.columnSpan: 2
            Layout.topMargin: 8
        }
        Label {
            text: qsTr("%1 does not connect to the internet.").arg(preferences.app.appName)
            wrapMode: Text.Wrap
            Layout.columnSpan: 2
            Layout.fillWidth: true
        }
    }
}
