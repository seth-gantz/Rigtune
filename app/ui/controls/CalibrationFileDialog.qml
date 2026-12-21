// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs

// Picks a mic calibration file (DESIGN.md §5.7, §6.2): OSM reads text
// files of frequency and gain pairs.
FileDialog {
    title: qsTr("Load mic calibration")
    fileMode: FileDialog.OpenFile
    nameFilters: [qsTr("Calibration files (*.txt *.frd *.cal)"), qsTr("All files (*)")]
}
