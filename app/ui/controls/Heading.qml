// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import App.Ui

// A section heading (DESIGN.md §10.2): 12 px, upper case, letter-spaced.
Label {
    font.pixelSize: Theme.headingSize
    font.weight: Font.DemiBold
    font.capitalization: Font.AllUppercase
    font.letterSpacing: 1
    color: Theme.textSecondary
    Accessible.role: Accessible.Heading
}
