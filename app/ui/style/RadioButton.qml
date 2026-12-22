// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Fusion as F
import QtQuick.Controls.Fusion.impl
import App.Ui

// Fusion's radio button with a 3:1 outline (D60, WCAG 1.4.11).
F.RadioButton {
    id: button

    indicator: RadioIndicator {
        x: button.text ? (button.mirrored ? button.width - width - button.rightPadding : button.leftPadding)
                       : button.leftPadding + (button.availableWidth - width) / 2
        y: button.topPadding + (button.availableHeight - height) / 2
        control: button
        border.color: button.visualFocus ? F.Fusion.highlightedOutline(button.palette) : Theme.fieldOutline
    }
}
