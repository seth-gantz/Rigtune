// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Fusion as F
import QtQuick.Controls.Fusion.impl
import App.Ui

// Fusion's text area with a 3:1 outline (D60, WCAG 1.4.11).
F.TextArea {
    id: area

    background: TextFieldBackground {
        control: area
        border.color: area.activeFocus ? F.Fusion.highlightedOutline(area.palette) : Theme.fieldOutline
    }
}
