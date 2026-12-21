// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// A menu item that runs a command of the registry (DESIGN.md §4), with the
// command's shortcut at the right (Fusion's MenuItem does not draw one).
// A disabled item says why in its tooltip.
MenuItem {
    id: item

    required property AppViewModel app
    required property string commandId
    property string shortcutText
    property string reason
    // bumped by the menu each time it opens, so enabled and checked are
    // read again, and a text that changes ("Undo Rename 'Main L'")
    property int revision: 0
    property bool liveText: false

    onRevisionChanged: {
        if (liveText)
            text = app.commands.text(commandId)
    }

    enabled: revision >= 0 && app.commands.isEnabled(commandId)
    checked: revision >= 0 && checkable && app.commands.isChecked(commandId)

    onTriggered: app.commands.trigger(commandId)

    ToolTip.visible: !enabled && hovered && reason !== ""
    ToolTip.delay: 700
    ToolTip.text: reason

    contentItem: RowLayout {
        readonly property real indicatorPadding: item.checkable && item.indicator ? item.indicator.width + item.spacing : 0
        spacing: 24

        Label {
            Layout.leftMargin: parent.indicatorPadding
            text: item.text
            color: item.enabled ? (item.highlighted ? item.palette.highlightedText : item.palette.text) : Theme.textSecondary
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Label {
            visible: item.shortcutText !== ""
            text: item.shortcutText
            color: item.highlighted ? item.palette.highlightedText : Theme.textSecondary
        }
    }
}
