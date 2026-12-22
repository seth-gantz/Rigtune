// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import App.Ui

// The focus ring of DESIGN.md §17.1 (D71): 2 px of accent just outside the
// item with keyboard focus, shown while the keyboard is in use. One ring
// for the window, drawn in the overlay above the popups, so Fusion's
// controls and the app's own items get the same ring, and a panel's edge
// never cuts it off. It moves when its item or an item around it moves,
// and is clipped where a scrolled view clips its item.
Item {
    id: ring

    required property Window host
    property bool shown: false   // the keyboard is in use

    // what the ring goes around: the item Tab reached, which holds the
    // focus or is the scope around it; for a spin box's or combo box's
    // editor, the box; for a list, its current row (the list without one)
    readonly property Item target: {
        let item = host.activeFocusItem
        for (let p = item ? item.parent : null, i = 0; p && i < 3; p = p.parent, ++i) {
            if (p instanceof T.SpinBox || p instanceof T.ComboBox) {
                item = p
                break
            }
        }
        while (item && !item.activeFocusOnTab)
            item = item.parent
        if (!item)
            return null
        const list = item as ListView
        return list && list.currentItem ? list.currentItem : item
    }
    readonly property real gap: 2

    property var watched: []   // [object, signal] pairs place() listens to

    function place() {
        if (!target || !target.visible || !parent) {
            frame.visible = false
            return
        }
        const r = target.mapToItem(parent, 0, 0, target.width, target.height)
        // inside the window, over the item's edge where it touches one
        const left = Math.max(0, r.x - gap - 2), top = Math.max(0, r.y - gap - 2)
        const right = Math.min(parent.width, r.x + r.width + gap + 2)
        const bottom = Math.min(parent.height, r.y + r.height + gap + 2)
        // the views that clip it, with room for the ring at their edges
        let clipLeft = -1e9, clipTop = -1e9, clipRight = 1e9, clipBottom = 1e9
        for (let p = target.parent; p && p !== parent; p = p.parent) {
            if (p.clip) {
                const c = p.mapToItem(parent, 0, 0, p.width, p.height)
                clipLeft = Math.max(clipLeft, c.x - gap - 2)
                clipTop = Math.max(clipTop, c.y - gap - 2)
                clipRight = Math.min(clipRight, c.x + c.width + gap + 2)
                clipBottom = Math.min(clipBottom, c.y + c.height + gap + 2)
            }
        }
        clipper.x = Math.max(left, clipLeft)
        clipper.y = Math.max(top, clipTop)
        clipper.width = Math.max(0, Math.min(right, clipRight) - clipper.x)
        clipper.height = Math.max(0, Math.min(bottom, clipBottom) - clipper.y)
        frame.x = left - clipper.x
        frame.y = top - clipper.y
        frame.width = right - left
        frame.height = bottom - top
        frame.visible = clipper.width > 0 && clipper.height > 0
    }

    function watch() {
        for (const [object, signal] of watched) {
            try {
                object[signal].disconnect(place)
            } catch (error) {
                // deleted with its row
            }
        }
        const list = []
        for (let p = target; p && p !== parent; p = p.parent) {
            for (const signal of ["xChanged", "yChanged", "widthChanged", "heightChanged", "visibleChanged"])
                list.push([p, signal])
            if (p instanceof Flickable)
                list.push([p, "contentXChanged"], [p, "contentYChanged"])
        }
        for (const [object, signal] of list)
            object[signal].connect(place)
        watched = list
        place()
    }

    parent: Overlay.overlay
    anchors.fill: parent
    z: 1000000   // above the popups
    enabled: false
    visible: shown && target !== null

    onTargetChanged: watch()
    onVisibleChanged: if (visible) place()

    Item {
        id: clipper
        clip: true

        Rectangle {
            id: frame
            objectName: "focusRing"
            color: "transparent"
            border.width: 2
            border.color: Theme.accent
            radius: 4
        }
    }
}
