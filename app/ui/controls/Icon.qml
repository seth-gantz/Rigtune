// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.impl as Impl
import App.Ui

// A Lucide icon (DESIGN.md §10.1) in any colour. Lucide draws with
// currentColor, which a plain Image renders black; the Qt Controls styles
// tint their icons with IconImage, and this is the one place the app uses
// it (D56). Decorative: screen readers skip it, so the text or the
// control beside it carries the meaning.
Impl.IconImage {
    property string iconName
    property int size: 16

    source: iconName !== "" ? "qrc:/icons/" + iconName + ".svg" : ""
    sourceSize: Qt.size(size, size)
    color: Theme.textPrimary
    Accessible.ignored: true
}
