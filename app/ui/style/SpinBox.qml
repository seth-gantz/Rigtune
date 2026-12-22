// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Fusion as F
import App.Ui

// Fusion's spin box with a 3:1 outline (D60, WCAG 1.4.11). Fusion builds
// the frame inline, so the outline is rebound once it exists; the rest
// of the frame is Fusion's.
F.SpinBox {
    id: control

    function outlineFrame() {
        const frame = background as Rectangle
        if (frame)
            frame.border.color = Qt.binding(() => control.activeFocus ? F.Fusion.highlightedOutline(control.palette)
                                                                      : Theme.fieldOutline)
    }

    onBackgroundChanged: outlineFrame()
    Component.onCompleted: outlineFrame()
}
