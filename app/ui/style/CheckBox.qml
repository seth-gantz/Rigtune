// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Fusion as F
import QtQuick.Controls.Fusion.impl
import App.Ui

// Fusion's check box with a 3:1 outline (D60, WCAG 1.4.11): Fusion draws
// it from the window colour, about 1.6:1 on the panel.
F.CheckBox {
    id: box

    indicator: CheckIndicator {
        x: box.text ? (box.mirrored ? box.width - width - box.rightPadding : box.leftPadding)
                    : box.leftPadding + (box.availableWidth - width) / 2
        y: box.topPadding + (box.availableHeight - height) / 2
        baseLightness: box.enabled ? 1.25 : 1.0
        control: box
        border.color: box.visualFocus ? F.Fusion.highlightedOutline(box.palette) : Theme.fieldOutline
    }
}
