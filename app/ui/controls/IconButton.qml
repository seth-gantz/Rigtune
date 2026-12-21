// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import App.Ui

// A tool button with a Lucide icon (DESIGN.md §10.1). Icon-only buttons
// carry their tooltip as accessible name; every button shows its tooltip
// on hover and on keyboard focus after 700 ms (§5.7, §17.2).
ToolButton {
    id: button

    property string iconName
    property string tip
    property color iconColor: Theme.textPrimary

    icon.source: iconName ? "qrc:/icons/" + iconName + ".svg" : ""
    icon.color: enabled ? iconColor : Theme.textSecondary
    icon.width: 18
    icon.height: 18
    display: text ? AbstractButton.TextBesideIcon : AbstractButton.IconOnly
    // a click does not take focus, so Space keeps starting and stopping
    // measuring (D55); Tab still reaches the button
    focusPolicy: Qt.TabFocus

    ToolTip.visible: tip !== "" && (hovered || visualFocus)
    ToolTip.delay: 700
    ToolTip.text: tip

    Accessible.name: text !== "" ? text : tip
    Accessible.description: tip
}
