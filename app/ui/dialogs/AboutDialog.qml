// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.ViewModels
import App.Ui

// About (DESIGN.md §16.1). The attribution line is one of the two places
// the original project's name may appear (CLAUDE.md rule 7). [Source code]
// opens the fork's repository once its URL is set (open question 10).
// Builds with ASIO show its logo and trademark line (D21).
AppDialog {
    id: about

    required property AppViewModel app

    width: 560
    padding: 24
    title: qsTr("About %1").arg(app.appName)
    standardButtons: Dialog.Close

    ColumnLayout {
        width: parent.width
        spacing: 12

        RowLayout {
            spacing: 16
            Image {
                objectName: "aboutIcon"
                source: "qrc:/app-icon/rigtune-128.png"
                sourceSize: Qt.size(128, 128)
                Layout.preferredWidth: 64
                Layout.preferredHeight: 64
                smooth: true
                mipmap: true
                Accessible.ignored: true
            }
            ColumnLayout {
                spacing: 4
                Label {
                    text: about.app.appName
                    font.pixelSize: 22
                    font.weight: Font.DemiBold
                }
                Label {
                    text: about.app.versionText
                    color: Theme.textSecondary
                }
            }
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
                objectName: "aboutSource"
                text: qsTr("Source code")
                visible: about.app.sourceUrl.toString() !== ""
                onClicked: Qt.openUrlExternally(about.app.sourceUrl)
            }
            Button {
                id: noticesButton
                objectName: "aboutNoticesButton"
                text: qsTr("Third-party notices")
                checkable: true
            }
        }
        // ASIO builds (Windows): the unchanged logo artwork for the theme,
        // at least 48 px tall, and the trademark line (ARCHITECTURE.md §8)
        RowLayout {
            visible: about.app.asioBuilt
            spacing: 12
            Image {
                objectName: "aboutAsioLogo"
                source: !about.app.asioBuilt ? ""
                        : Theme.dark ? "qrc:/asio/ASIO-compatible-logo-Steinberg-R-white-transparent-RGB.png"
                                     : "qrc:/asio/ASIO-compatible-logo-Steinberg-TM-BW.png"
                fillMode: Image.PreserveAspectFit
                Layout.preferredHeight: 48
                Layout.preferredWidth: implicitHeight > 0 ? 48 * implicitWidth / implicitHeight : 48
                smooth: true
                mipmap: true
                Accessible.name: qsTr("ASIO Compatible logo")
            }
            Label {
                text: qsTr("ASIO is a registered trademark of Steinberg Media Technologies GmbH.")
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }
        ScrollView {
            objectName: "aboutNotices"
            visible: noticesButton.checked
            Layout.fillWidth: true
            Layout.preferredHeight: 240
            TextArea {
                readOnly: true
                wrapMode: TextEdit.Wrap
                font.family: "monospace"
                font.pixelSize: 11
                text: about.app.noticesText
                Accessible.name: qsTr("Third-party notices")
            }
        }
    }
}
