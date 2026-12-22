// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import App.Ui

// The ASIO Compatible logo (ARCHITECTURE.md §8): Steinberg's artwork,
// unchanged and at least 48 px tall, white on the dark theme and black and
// white on the light one. Only builds with ASIO hold the artwork, so
// `shown` is false elsewhere; the item then takes no room.
Item {
    id: logo

    property bool shown: false

    implicitWidth: shown && image.implicitHeight > 0 ? 48 * image.implicitWidth / image.implicitHeight : 0
    implicitHeight: shown ? 48 : 0
    Layout.preferredWidth: implicitWidth
    Layout.preferredHeight: implicitHeight

    Image {
        id: image
        objectName: "asioLogo"
        anchors.fill: parent
        visible: logo.shown
        source: !logo.shown ? ""
                : Theme.dark ? "qrc:/asio/ASIO-compatible-logo-Steinberg-R-white-transparent-RGB.png"
                             : "qrc:/asio/ASIO-compatible-logo-Steinberg-TM-BW.png"
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
        Accessible.role: Accessible.Graphic
        Accessible.name: qsTr("ASIO Compatible logo")
    }
}
