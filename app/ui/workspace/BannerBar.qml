// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// The banner at the top of the plot stack (DESIGN.md §5.9): one at a time,
// newest first, with its actions and a close button.
Rectangle {
    id: bar

    required property BannerViewModel banners

    readonly property var look: {
        switch (banners.kind) {
        case BannerViewModel.Warning: return ["triangle-alert", Theme.warningText]
        case BannerViewModel.Error: return ["circle-x", Theme.critical]
        }
        return ["info", Theme.accent]
    }

    visible: banners.visible
    implicitHeight: visible ? row.implicitHeight + 12 : 0
    color: Qt.alpha(look[1], Theme.dark ? 0.16 : 0.10)
    border.color: Qt.alpha(look[1], 0.5)

    Accessible.role: Accessible.AlertMessage
    Accessible.name: banners.text

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 6
        spacing: 8

        Icon {
            iconName: bar.look[0]
            color: bar.look[1]
            size: 18
        }
        Label {
            text: bar.banners.text
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Repeater {
            model: bar.banners.actions
            Button {
                required property int index
                required property string modelData
                text: modelData
                onClicked: bar.banners.trigger(index)
            }
        }
        Label {
            visible: bar.banners.count > 1
            text: qsTr("1 of %1").arg(bar.banners.count)
            color: Theme.textSecondary
        }
        IconButton {
            iconName: "x"
            tip: qsTr("Close")
            onClicked: bar.banners.dismiss()
        }
    }
}
