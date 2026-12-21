// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// A section heading of the Traces panel (DESIGN.md §5.6), with the Show
// hidden toggle (Shift+H) when there are hidden traces.
RowLayout {
    id: header

    property string title
    property bool showHiddenButton: false
    required property TracesViewModel traces

    height: 32
    spacing: 4

    Heading {
        text: header.title
        Layout.leftMargin: 12
        Layout.fillWidth: true
    }
    Button {
        visible: header.showHiddenButton && (header.traces.hiddenCount > 0 || header.traces.showHidden)
        flat: true
        checkable: true
        checked: header.traces.showHidden
        text: qsTr("Show hidden")
        font.pixelSize: Theme.headingSize
        focusPolicy: Qt.TabFocus
        onToggled: header.traces.showHidden = checked
        Layout.rightMargin: 6
        Layout.preferredHeight: 26
        ToolTip.visible: hovered
        ToolTip.delay: 700
        ToolTip.text: qsTr("Show hidden traces in the list (Shift+H)")
    }
}
