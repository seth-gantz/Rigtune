// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import App.ViewModels
import App.Ui

// File ▸ Open recent (DESIGN.md §4, §15): the session's recent files, then
// "Clear list". Opening goes through the window, which asks about unsaved
// changes first.
Menu {
    id: recentMenu

    required property AppViewModel app
    signal openRecent(url file)

    title: qsTr("Open recent")
    enabled: app.session.recentFiles.length > 0

    Instantiator {
        model: recentMenu.app.session.recentFiles
        delegate: MenuItem {
            required property string modelData
            // the file name, then its folder in the tooltip
            text: modelData.substring(modelData.replace(/\\/g, "/").lastIndexOf("/") + 1)
            ToolTip.visible: hovered
            ToolTip.delay: 700
            ToolTip.text: modelData
            onTriggered: recentMenu.openRecent(recentMenu.app.session.urlOf(modelData))
        }
        onObjectAdded: (index, object) => recentMenu.insertItem(index, object)
        onObjectRemoved: (index, object) => recentMenu.removeItem(object)
    }
    MenuSeparator {}
    MenuItem {
        text: qsTr("Clear list")
        onTriggered: recentMenu.app.commands.trigger("file.clearRecent")
    }
}
