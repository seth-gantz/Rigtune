// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import App.ViewModels
import App.Ui

// The menu bar (DESIGN.md §4), generated from the command registry: every
// command with a menu, in the registry's order, with its submenus and
// separators. File ▸ Open recent lists the session's recent files.
MenuBar {
    id: bar

    required property AppViewModel app
    signal openRecent(url file)

    Component {
        id: itemComponent
        CommandMenuItem {}
    }
    Component {
        id: separatorComponent
        MenuSeparator {}
    }
    Component {
        id: menuComponent
        Menu {}
    }
    Component {
        id: recentComponent
        RecentFilesMenu {}
    }

    // fills `menu` from the registry; returns its command items. Items are
    // created in the menu's content item, as an Item needs a visual parent
    // and the Menu itself is not one; addItem() then moves them in place.
    function fill(menu, name) {
        const items = []
        const submenus = {}
        const entries = bar.app.commands.menuEntries(name)
        for (const entry of entries) {
            let target = menu
            if (entry.submenu !== "") {
                if (!submenus[entry.submenu]) {
                    if (entry.separator)
                        menu.addItem(separatorComponent.createObject(menu.contentItem))
                    submenus[entry.submenu] = menuComponent.createObject(menu, {title: entry.submenu})
                    menu.addMenu(submenus[entry.submenu])
                }
                target = submenus[entry.submenu]
            } else if (entry.separator) {
                menu.addItem(separatorComponent.createObject(menu.contentItem))
            }
            const item = itemComponent.createObject(target.contentItem, {
                app: bar.app,
                commandId: entry.commandId,
                text: entry.text,
                shortcutText: entry.shortcut,
                reason: entry.reason,
                checkable: entry.checkable,
                liveText: entry.live
            })
            target.addItem(item)
            items.push(item)
            if (entry.commandId === "file.open") {
                const recent = recentComponent.createObject(menu, {app: bar.app})
                recent.openRecent.connect(bar.openRecent)
                menu.addMenu(recent)
            }
        }
        return items
    }

    Instantiator {
        model: bar.app.commands.menus
        delegate: Menu {
            id: menu
            required property string modelData
            required property int index
            property var commandItems: []

            title: "&" + modelData
            onAboutToShow: {
                bar.app.commands.refresh()
                for (const item of commandItems)
                    item.revision++
            }
            Component.onCompleted: commandItems = bar.fill(menu, modelData)
        }
        onObjectAdded: (index, object) => bar.insertMenu(index, object)
        onObjectRemoved: (index, object) => bar.removeMenu(object)
    }
}
