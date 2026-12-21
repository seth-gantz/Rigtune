// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import App.Ui

// A dialog box with the app's look, centred in the window: the panel
// colour, a rounded border, and a title set in from the edge as far as the
// content (Fusion's own title sits 6 px from the corner).
Dialog {
    id: dialog

    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    padding: 20

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.grid
        radius: 8
    }

    header: Label {
        visible: dialog.title !== ""
        text: dialog.title
        leftPadding: dialog.leftPadding
        rightPadding: dialog.rightPadding
        topPadding: 16
        elide: Text.ElideRight
        font.pixelSize: Theme.bodySize + 4
        font.weight: Font.DemiBold
        Accessible.role: Accessible.Heading
    }
}
