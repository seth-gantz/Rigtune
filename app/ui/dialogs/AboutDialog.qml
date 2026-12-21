// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// About (DESIGN.md §16.1). The attribution line is one of the two places
// the original project's name may appear (CLAUDE.md rule 7). The fork's
// source URL is open question 2; until it is decided [Source code] is not
// shown.
AppDialog {
    id: about

    required property AppViewModel app

    width: 520
    padding: 24
    title: qsTr("About %1").arg(app.appName)
    standardButtons: Dialog.Close

    ColumnLayout {
        width: parent.width
        spacing: 12

        Label {
            text: about.app.appName
            font.pixelSize: 22
            font.weight: Font.DemiBold
        }
        Label {
            text: about.app.versionText
            color: Theme.textSecondary
        }
        Label {
            Layout.topMargin: 8
            text: qsTr("Based on Open Sound Meter by Pavel Smokotnin")
        }
        Label {
            text: "<a href=\"https://github.com/psmokotnin/osm\">https://github.com/psmokotnin/osm</a>"
            textFormat: Text.StyledText
            linkColor: Theme.accent
            onLinkActivated: (link) => Qt.openUrlExternally(link)
            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
        }
        Label {
            Layout.topMargin: 8
            text: qsTr("Licensed under the GNU General Public License v3.0.")
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        RowLayout {
            spacing: 8
            Button {
                text: qsTr("View licence")
                onClicked: Qt.openUrlExternally("https://www.gnu.org/licenses/gpl-3.0.html")
            }
            Button {
                text: qsTr("Third-party notices")
                onClicked: notices.visible = !notices.visible
            }
        }
        Label {
            id: notices
            visible: false
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            color: Theme.textSecondary
            text: qsTr("Qt: LGPL-3.0 or GPL-3.0, The Qt Company.\nLucide icons: ISC licence, Lucide Contributors.\nInferno colour map: CC0, by Nathaniel J. Smith and Stefan van der Walt.")
        }
    }
}
