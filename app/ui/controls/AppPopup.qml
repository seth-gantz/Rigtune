// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls

// A popup a screen reader announces by name (DESIGN.md §17.2). A Popup is
// not an Item, so `Accessible` can't attach to it; Qt reads a popup's name
// from the item that shows it, which a Dialog's title sets. This sets it
// from `accessibleName` for the popups that have no title.
Popup {
    id: popup

    property string accessibleName

    function nameShowingItem() {
        const item = popup.background ? popup.background.parent : null
        if (item)
            item.Accessible.name = popup.accessibleName
    }

    onAccessibleNameChanged: nameShowingItem()
    onBackgroundChanged: nameShowingItem()
    Component.onCompleted: nameShowingItem()
}
