// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Fusion as F
import QtQuick.Controls.Fusion.impl
import App.Ui

// Fusion's text field with a 3:1 outline (D60, WCAG 1.4.11): an empty
// field is found by its outline alone.
F.TextField {
    id: field

    background: TextFieldBackground {
        control: field
        border.color: field.activeFocus ? F.Fusion.highlightedOutline(field.palette) : Theme.fieldOutline
    }
}
