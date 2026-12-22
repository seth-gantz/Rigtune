// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import App.ViewModels

// The banner area's live region (DESIGN.md §17.2): a screen reader hears
// each new banner, the test signal starting and stopping, and clipping,
// without moving focus. An error banner and clipping interrupt; the rest
// wait their turn. Accessible.announce() reaches VoiceOver, Narrator and
// AT-SPI where Qt supports announcements.
Item {
    id: announcer

    required property BannerViewModel banners
    required property StatusViewModel status

    readonly property string bannerText: banners.visible ? banners.text : ""
    readonly property bool playing: status.signalPlaying
    readonly property bool clipping: status.meters.anyClipped

    function say(text, urgent) {
        if (text !== "")
            Accessible.announce(text, urgent ? Accessible.AnnouncementPoliteness.Assertive
                                         : Accessible.AnnouncementPoliteness.Polite)
    }

    onBannerTextChanged: say(bannerText, banners.kind === BannerViewModel.Error)
    onPlayingChanged: say(status.signalAccessibleText, false)
    onClippingChanged: {
        if (clipping)
            say(status.meters.clippedText, true)
    }
}
