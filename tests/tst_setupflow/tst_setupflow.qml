// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls
import QtTest
import App.Charts
import App.ViewModels
import App.Ui

// The Setup assistant through its interface (PLAN.md §3.2, DESIGN.md §6):
// both paths, the level check's message for every row of its table (§6.3,
// D18), the delay found within one sample of the simulated one, and a run
// through Setup and the main actions with the keyboard alone.
//
// The simulated interface (tst_setupflow.cpp): input 0 carries what Out 1
// plays, as a loopback cable would; inputs 1-7 are the mics below, each
// the reference delayed, scaled and with its own noise. Pink noise at a
// generator level of L (a peak ceiling, D43) reads about L - 15.8 dBFS on
// the slow meter and between L - 2.9 and L - 4.3 dBFS peak (the largest
// sample of the last second, over this test's runs), so at the test's
// level of -20 dBFS a mic of gain G dB reads about -35.8 + G slow and
// -23.6 + G peak. The mics' own noise, 0.01 of the reference, is -60 dBFS:
// the room noise Setup measures before the signal starts.
//
// Each gain sits in the middle of its row's band of the level table (see
// the comment on each). The bands judged on the slow meter (a 1 s RMS,
// within ±0.5 dB of its expected level) are 7 to 10 dB wide and each gain
// is at least 2 dB from both edges. The "very hot" band is judged on the
// peak and is only 2.9 dB wide (-3 to -0.1 dBFS): +22 dB centres the
// 1.4 dB spread of peaks in it, 0.7 dB from either edge, the most this
// table allows.
TestCase {
    id: testCase
    name: "SetupFlow"
    when: windowShown
    width: 100
    height: 100

    readonly property real testLevel: -20
    // where Setup starts the signal (§6.3; SetupViewModel::START_LEVEL)
    readonly property real startLevel: -40

    readonly property var mics: [
        // In 2: 24 dB above the room noise (good: 20 or more), peak -24
        {name: "Good mic", delay: 48, gain: 0, noise: 0.01},
        // In 3: 15 dB above (usable: 10 to 20)
        {name: "Distant mic", delay: 96, gain: -9, noise: 0.01},
        // In 4: 8 dB above with its noise (too quiet: 3 to 10)
        {name: "Quiet mic", delay: 96, gain: -17, noise: 0.01},
        // In 5: 0.1 dB above (doesn't hear the signal: below 3)
        {name: "Deaf mic", delay: 96, gain: -40, noise: 0.01},
        // In 6: peak -0.9 to -2.3 dBFS (very hot: -3 to -0.1)
        {name: "Hot mic", delay: 96, gain: 22, noise: 0.01},
        // In 7: peak about +6 dBFS (clipping: -0.1 or more)
        {name: "Clipping mic", delay: 96, gain: 30, noise: 0.01},
        // In 8: silence (no signal on a reference: below -60)
        {name: "Dead input", silent: true}
    ]

    readonly property string goodPrefix: "Good — "
    readonly property var messages: ({
        clipping: "Clipping. Turn down the input gain on your interface.",
        unheard: "The mic doesn't hear the test signal. Is the amp on? Is the mic plugged into %1, with phantom power if it needs it?",
        quiet: "Too quiet. Turn up the test signal or the amp, or move the mic closer.",
        usable: "Usable, but louder gives cleaner results.",
        micHot: "The mic is very hot. Turn down its input gain a little.",
        noReference: "No signal on the reference input. Check the loopback cable from %1 to %2.",
        referenceHot: "The reference is very hot. Turn down its input gain a little.",
        good: "Good"
    })

    Component {
        id: mainComponent
        Main {}
    }

    // reads the plots' values as the crosshair readout does (§5.5)
    CrosshairReadout {
        id: probe
        types: [FrequencyPlot.Magnitude]
    }

    property var app: null
    property var window: null

    function init() {
        app = harness.createApp(mics)
        window = createTemporaryObject(mainComponent, testCase,
                                       {app: app, width: harness.windowSize.width, height: harness.windowSize.height})
        verify(window, "the main window")
        window.show()
        window.requestActivate()
        tryVerify(() => window.active, 5000, "the window is active")
        app.startUp()
        tryVerify(() => {
            const tune = find("setupTune")
            return tune !== null && tune.visible && tune.height > 0
        }, 5000, "Setup is shown")
    }

    function cleanup() {
        if (app)
            harness.stop(app)
        app = null
    }

    // --- helpers

    // with SETUPFLOW_SCREENSHOTS set: the whole window, sheet included
    function snap(name) {
        if (harness.screenshots === "")
            return
        waitForPolish(window)
        wait(50)
        let root = window.contentItem
        while (root.parent)
            root = root.parent
        grabImage(root).save(harness.screenshots + "/" + name + ".png")
    }

    // from the window's root item: the overlay that holds the popups (the
    // Setup sheet, the dialogs) is beside ApplicationWindow's contentItem
    // (popups not open are in no item's children: then the window's
    // QObject children, where their declaring items live)
    function find(name) {
        let root = window.contentItem
        while (root.parent)
            root = root.parent
        return findChild(root, name) || findChild(window, name)
    }
    // every item called `name` under `item`, such as the rows' labels
    function findAll(item, name, found) {
        if (item.objectName === name)
            found.push(item)
        for (const child of item.children)
            findAll(child, name, found)
        return found
    }
    function shown(name) {
        const item = find(name)
        verify(item, name + " exists")
        verify(item.visible, name + " is shown")
        return item
    }
    // a click in the middle of `name`, once the layouts have settled
    function click(name) {
        waitForPolish(window)
        const item = shown(name)
        verify(item.enabled, name + " is enabled")
        verify(item.width > 0 && item.height > 0, name + " has a size")
        mouseClick(item)
    }
    function isInside(item, ancestor) {
        for (let p = item; p; p = p.parent) {
            if (p === ancestor)
                return true
        }
        return false
    }
    // what the ring goes around (§17.1): the item Tab reached, the focus
    // item or a scope around it; a list's current row
    function ringedItem(focus) {
        let item = focus
        while (item && !item.activeFocusOnTab)
            item = item.parent
        return item instanceof ListView && item.currentItem ? item.currentItem : item
    }
    // §17.1: the focus ring, 2 px of accent, is around `item`
    function ringAround(item, what) {
        const ring = find("focusRing")
        verify(ring, "the focus ring")
        tryVerify(() => ring.visible, 1000, "the focus ring shows on " + what)
        compare(ring.border.width, 2)
        verify(Qt.colorEqual(ring.border.color, Theme.accent), "the ring is accent")
        const r = item.mapToItem(null, 0, 0, item.width, item.height)
        const f = ring.mapToItem(null, 0, 0, ring.width, ring.height)
        // outside the item, or at the window's edge where the item touches it
        verify(f.x <= Math.max(0, r.x - 2) && f.y <= Math.max(0, r.y - 2)
               && f.x + f.width >= Math.min(window.width, r.x + r.width + 2)
               && f.y + f.height >= Math.min(window.height, r.y + r.height + 2), "the ring goes round " + what)
    }

    // Tab until `name` has the focus; fails if it is not in the tab chain
    function tabTo(name, reverse) {
        const target = shown(name)
        for (let i = 0; i < 60; ++i) {
            if (target.activeFocus)
                return
            keyClick(Qt.Key_Tab, reverse ? Qt.ShiftModifier : Qt.NoModifier)
        }
        fail(name + " can't be reached with Tab")
    }
    // the input's row, scrolled into view to be clicked (the rows come
    // with the meters, at the first tick of the monitor)
    function showInput(index) {
        const rows = find("setupInputs")
        verify(rows, "the inputs")
        tryVerify(() => rows.count > index, 2000, "input " + (index + 1) + " is listed")
        const row = rows.itemAt(index)
        const view = row.parent.parent.parent   // Column, its contentItem, the Flickable
        view.reveal(row)
        waitForPolish(window)
    }
    function chooseInputs(mic, reference) {
        showInput(mic)
        click("setupMic" + mic)
        if (reference >= 0) {
            showInput(reference)
            click("setupReference" + reference)
        }
        compare(app.setup.micChannel, mic)
        if (reference >= 0)
            compare(app.setup.referenceChannel, reference)
        compare(app.setup.channelsError, "")
    }
    // ⓪ → ③ by clicks; the device is set directly (the combo's own keys are
    // in test_keyboardOnly)
    function toLevelStep(mic, reference) {
        snap("setup-0-mode")
        click("setupTune")
        compare(app.setup.step, 1)
        app.setup.deviceId = harness.deviceId
        snap("setup-1-interface")
        click("setupNext")
        compare(app.setup.step, 2)
        showInput(0)
        snap("setup-2-channels")
        chooseInputs(mic, reference)
        click("setupNext")
        compare(app.setup.step, 3)
    }
    // the room noise, the fade to `level`, then a full second of meters
    function settleAt(level) {
        verify(app.setup.listening, "listening to the room first")
        verify(!app.generator.playing)
        tryVerify(() => !app.setup.listening, 4000, "the room noise is measured")
        tryVerify(() => app.generator.playing, 1000, "the signal starts")
        compare(app.generator.level, startLevel)
        shown("setupStopSignal")
        app.generator.level = level
        tryVerify(() => !app.generator.fading, 5000, "the fade ends")
        // the slow meter is a 1 s RMS, the peak the last second's (D42),
        // and the verdicts update every 100 ms
        wait(1300)
    }
    // why a label is cut short: its width against the text's, and the font
    function fit(label) {
        return label.width.toFixed(1) + " of " + label.implicitWidth.toFixed(1) + " px wide, "
                + label.font.family + " " + label.font.pixelSize + " px"
    }
    function verdict(name, status, text, icon) {
        const row = shown(name)
        compare(row.status, status, name)
        if (text.endsWith("— "))
            verify(row.shownText.startsWith(text), row.shownText)
        else
            compare(row.shownText, text, name)
        compare(row.look[0], icon, name)
    }
    function statusIcon(status) {
        return status === SetupViewModel.Good ? "circle-check"
             : status === SetupViewModel.Warning ? "triangle-alert" : "circle-x"
    }

    // --- tests


    // §6 "Tune a sound system": all five steps, then the workspace.
    function test_tuneSystem() {
        compare(app.setup.stepNumbers, [1, 2, 3, 4, 5])
        toLevelStep(1, 0)
        compare(app.traces.liveCount, 1)

        // ③ starts quiet: too quiet at -40, good after seven Louder clicks
        settleAt(startLevel)
        console.log("level -40:", harness.levels(app, 1))
        verdict("setupMicVerdict", SetupViewModel.Warning, messages.quiet, "triangle-alert")
        verdict("setupReferenceVerdict", SetupViewModel.Good, messages.good, "circle-check")
        for (let i = 0; i < 7; ++i)
            click("setupLouder")
        compare(app.generator.level, -19)
        tryVerify(() => !app.generator.fading, 3000)
        wait(1300)
        console.log("level -19:", harness.levels(app, 1))
        verdict("setupMicVerdict", SetupViewModel.Good, goodPrefix, "circle-check")
        snap("setup-3-level")
        click("setupNext")

        // ④ the delay: 48 samples simulated. Within one sample (PLAN §3.2):
        // the finder takes the impulse response's peak, whose neighbour can
        // be as high when the mic's noise adds to it.
        compare(app.setup.step, 4)
        verify(app.setup.finding)
        verify(!shown("setupNext").enabled, "Next waits for the delay")
        tryVerify(() => !app.setup.finding, 12000, "the delay is found")
        verify(app.setup.clearPeak, app.setup.delayMessage)
        verify(Math.abs(app.setup.delaySamples - 48) <= 1, "delay " + app.setup.delaySamples + " samples")
        compare(shown("setupDelayValue").text, app.setup.delayText)
        verify(app.setup.delayText.indexOf("ms") > 0, app.setup.delayText)
        snap("setup-4-delay")
        click("setupNext")

        // ⑤ save, then the workspace measuring with the delay applied
        compare(app.setup.step, 5)
        verify(!app.generator.playing, "the signal stops outside steps 3 and 4")
        const name = shown("setupPresetName")
        compare(name.text, app.setup.presetName)
        compare(shown("setupNext").text, "Finish")
        snap("setup-5-save")
        click("setupNext")
        tryVerify(() => !app.setup.open)
        tryVerify(() => find("setupNext") === null, 2000, "the sheet is gone")
        compare(app.layout.layout, LayoutViewModel.TransferFunction)
        verify(app.traces.measuring)
        verify(app.generator.playing, "it was playing in step 4, so it plays again (D49)")
        compare(app.traces.liveCount, 1)

        // The workspace shows the mic's response, 0 dB: Setup restarted the
        // averages once the signal was steady (D58), so the silent seconds
        // of step 3 and the fade-ins are not in them. Tolerance 0.5 dB, a
        // requirement: less than any EQ decision rests on, and a tenth of
        // the +4.7 dB those seconds left at 3.6 kHz. After 3 s of averages
        // the bins of a band scatter by about 0.05 dB (tst_simulated).
        tryVerify(() => !app.generator.fading, 4000)
        wait(3000)
        probe.traces = app.traces.chartTraces
        probe.pointsPerOctave = app.layout.pointsPerOctave
        for (const frequency of [125, 1000, 8000]) {
            probe.frequency = frequency
            probe.refresh()
            const magnitude = probe.value(0, 0)
            console.log("magnitude at", frequency, "Hz:", magnitude.toFixed(3), "dB")
            verify(Math.abs(magnitude) <= 0.5, magnitude + " dB at " + frequency + " Hz")
        }
        snap("workspace-transfer-function")
        plotHover()
    }

    // §5.6: the line under the pointer dims the other traces, as hovering
    // its row does; off the line, and out of the plot, they come back
    function plotHover() {
        app.traces.storeAllLive()
        compare(app.traces.count, 2)
        const slot = find("plotSlot0")
        const plot = findChild(slot, "frequencyPlot")
        const axis = findChild(slot, "valueAxis")
        verify(plot && axis, "the magnitude plot")
        const x = plot.width / 2
        probe.traces = app.traces.chartTraces
        probe.frequency = find("sharedAxis").toFrequency(x, plot.width)
        probe.refresh()
        const y = axis.toPosition(probe.value(0, 0), plot.height)
        const alphas = () => Array.from(app.traces.chartTraces).map(t => t.color.a.toFixed(2)).sort()
        compare(alphas(), ["1.00", "1.00"])

        mouseMove(plot, x, y)
        tryVerify(() => app.traces.hoveredIndex >= 0, 2000, "the line under the pointer is hovered")
        compare(slot.hoveredTrace, app.traces.chartTraces[app.traces.count - 1 - app.traces.hoveredIndex])
        compare(alphas(), ["0.35", "1.00"], "the other trace dimmed to 35 %")

        // 40 px above both lines (the snapshot is a copy of the live one)
        mouseMove(plot, x, y - 40)
        tryVerify(() => app.traces.hoveredIndex === -1, 2000, "off the line, nothing is hovered")
        compare(alphas(), ["1.00", "1.00"])

        mouseMove(plot, x, y)
        tryVerify(() => app.traces.hoveredIndex >= 0, 2000)
        mouseMove(find("statusBar"), 5, 5)
        tryVerify(() => app.traces.hoveredIndex === -1, 2000, "leaving the plot clears it")
        compare(alphas(), ["1.00", "1.00"])
    }

    // §6 "Measure level and spectrum only": no reference, no signal, no ④.
    function test_measureOnly() {
        click("setupMeasureOnly")
        compare(app.setup.mode, SetupViewModel.MeasureOnly)
        compare(app.setup.stepNumbers, [1, 2, 3, 5])
        app.setup.deviceId = harness.deviceId
        click("setupNext")
        compare(app.setup.step, 2)
        showInput(0)
        verify(!find("setupReference0").visible, "no reference to choose")
        chooseInputs(3, -1)
        click("setupNext")
        compare(app.setup.step, 3)
        tryVerify(() => !app.setup.listening, 4000)
        wait(300)
        verify(!app.generator.playing, "no test signal")
        verify(!find("setupStopSignal").visible)
        verify(!find("setupReferenceVerdict").visible)
        compare(app.setup.micStatus, -1)
        click("setupNext")
        compare(app.setup.step, 5)
        click("setupNext")
        tryVerify(() => !app.setup.open)
        compare(app.layout.layout, LayoutViewModel.RtaSpl)
        compare(app.traces.liveCount, 1)
        verify(app.traces.measuring)
    }

    // The level check (§6.3, D18), one row of each table per case: the mic
    // on one input, the reference on another.
    function test_levelCheck_data() {
        const S = SetupViewModel
        return [
            {tag: "mic good, reference good", mic: 1, reference: 0,
             micStatus: S.Good, micText: goodPrefix, referenceStatus: S.Good, referenceText: messages.good},
            {tag: "mic usable, no reference", mic: 2, reference: 7,
             micStatus: S.Warning, micText: messages.usable,
             referenceStatus: S.Error, referenceText: messages.noReference.arg("Out 1").arg("In 8")},
            {tag: "mic too quiet, reference hot", mic: 3, reference: 5,
             micStatus: S.Warning, micText: messages.quiet, referenceStatus: S.Warning, referenceText: messages.referenceHot},
            {tag: "mic unheard, reference clipping", mic: 4, reference: 6,
             micStatus: S.Error, micText: messages.unheard.arg("In 5"), referenceStatus: S.Error, referenceText: messages.clipping},
            {tag: "mic hot", mic: 5, reference: 0,
             micStatus: S.Warning, micText: messages.micHot, referenceStatus: S.Good, referenceText: messages.good},
            {tag: "mic clipping", mic: 6, reference: 0,
             micStatus: S.Error, micText: messages.clipping, referenceStatus: S.Good, referenceText: messages.good}
        ]
    }
    function test_levelCheck(data) {
        toLevelStep(data.mic, data.reference)
        settleAt(testLevel)
        console.log(data.tag + ":", harness.levels(app, data.mic), "|", harness.levels(app, data.reference))
        verdict("setupMicVerdict", data.micStatus, data.micText, statusIcon(data.micStatus))
        verdict("setupReferenceVerdict", data.referenceStatus, data.referenceText, statusIcon(data.referenceStatus))
    }

    // Not a test: with SETUPFLOW_SCREENSHOTS set, pictures of the windows
    // for the phase report (PLAN §3.4). Skipped otherwise.
    function test_zTour() {
        if (harness.screenshots === "")
            skip("screenshots only (SETUPFLOW_SCREENSHOTS)")
        // through Setup with the good mic
        click("setupTune")
        app.setup.deviceId = harness.deviceId
        click("setupNext")
        chooseInputs(1, 0)
        click("setupNext")
        tryVerify(() => !app.setup.listening, 4000)
        app.generator.level = -19
        tryVerify(() => !app.generator.fading, 5000)
        click("setupNext")
        tryVerify(() => !app.setup.finding, 12000)
        click("setupNext")
        click("setupNext")
        tryVerify(() => !app.setup.open)
        tryVerify(() => !app.generator.fading, 5000)
        wait(2500)

        // two snapshots, the second after a change, both selected
        keyClick(Qt.Key_S)
        wait(200)
        keyClick(Qt.Key_S)
        app.traces.select(1)
        app.traces.select(2, TracesViewModel.Toggle)
        wait(300)
        snap("workspace-multiselect")

        // Compare (§8): the live trace (A) against the first snapshot (B)
        app.traces.select(0)
        app.traces.select(1, TracesViewModel.Toggle)
        keyClick(Qt.Key_C)
        verify(app.compare.active && app.compare.ready)
        wait(1500)
        snap("compare")
        keyClick(Qt.Key_B)
        compare(app.compare.show, CompareViewModel.Before)
        wait(500)
        snap("compare-before")
        keyClick(Qt.Key_Escape)
        verify(!app.compare.active)
        app.traces.select(0)

        app.commands.trigger("app.palette")
        keyClick(Qt.Key_S)
        keyClick(Qt.Key_T)
        wait(300)
        snap("palette")
        keyClick(Qt.Key_Escape)

        app.commands.trigger("help.shortcuts")
        wait(300)
        snap("shortcut-sheet")
        keyClick(Qt.Key_Escape)

        app.commands.trigger("help.about")
        wait(300)
        snap("about")
        keyClick(Qt.Key_Escape)

        app.commands.trigger("edit.preferences")
        wait(300)
        snap("preferences")
        keyClick(Qt.Key_Escape)

        app.appearance.theme = AppearanceViewModel.Light
        wait(1500)
        snap("workspace-light")
        app.appearance.theme = AppearanceViewModel.Dark

        app.layout.layout = LayoutViewModel.RtaSpl
        wait(1500)
        snap("workspace-rta")
        app.layout.layout = LayoutViewModel.Impulse
        wait(1500)
        snap("workspace-impulse")
        app.layout.layout = LayoutViewModel.Spectrogram
        wait(3000)
        snap("workspace-spectrogram")
        app.layout.layout = LayoutViewModel.TransferFunction

        const wide = Qt.size(window.width, window.height)
        window.width = 1000
        window.height = 720
        wait(500)
        snap("workspace-narrow")
        app.commands.trigger("view.tracesPanel")
        wait(500)
        snap("workspace-narrow-traces-overlay")
        app.commands.trigger("view.tracesPanel")

        // an OSM 1.5 session (§15, D67): its group's members named with
        // the group, and the banners for the missing interface and the format
        window.width = wide.width
        window.height = wide.height
        verify(app.session.open(Qt.resolvedUrl("../fixtures/osm-1.5.2/session.osm")))
        wait(1500)
        snap("osm-session")
    }

    // An OSM 1.5 session (§15, D67): a group's members named with their
    // group, its "/" shown however short the name is cut; and no quality
    // badge on a trace without coherence (§5.6), which showed "-1%"
    // Driver (§6.1, D80): hidden with one backend; with two, between
    // Purpose and Interface in the tab order, and the Interface list holds
    // the chosen backend's interfaces. "ASIO" reads "ASIO®".
    function test_driver() {
        mouseClick(shown("setupTune"))
        compare(app.setup.step, 1)
        const driver = shown("setupDevice") && find("setupDriver")
        const device = find("setupDevice")
        // ALSA may list interfaces too, where the test runs
        compare(driver.visible, app.setup.drivers.length > 1)
        harness.addBackend(app, "ASIO", "second")
        tryVerify(() => driver.visible)
        verify(driver.model.indexOf("ASIO\u00AE") >= 0)
        app.setup.driver = "Simulated"
        tryCompare(device, "currentText", "Simulated interface")
        compare(device.count, 1)
        // Tab from Purpose
        driver.parent.children.find(c => c.Accessible && c.Accessible.name === "What do you want to do?").forceActiveFocus()
        keyClick(Qt.Key_Tab)
        verify(driver.activeFocus, "Tab from Purpose reaches Driver")
        keyClick(Qt.Key_Tab)
        verify(device.activeFocus, "Tab from Driver reaches Interface")

        app.setup.driver = "ASIO"
        tryCompare(device, "currentText", "ASIO interface")
        compare(device.count, 1)
        compare(app.setup.deviceId, "second")
        compare(driver.currentText, "ASIO\u00AE")
        snap("setup-driver")
        app.setup.driver = "Simulated"
        tryCompare(device, "currentText", "Simulated interface")
    }

    // About (DESIGN.md §16.1): the icon, [Source code] (open question 10),
    // the notices the packages carry, and, in builds without ASIO, no ASIO
    // logo or trademark line (D21)
    function test_about() {
        app.setup.close()
        tryVerify(() => !app.setup.open)
        verify(app.commands.trigger("help.about"))
        tryVerify(() => find("aboutIcon") && find("aboutIcon").visible)
        tryCompare(find("aboutIcon"), "status", Image.Ready)
        verify(find("aboutSource").visible, "Source code")
        compare(app.sourceUrl.toString(), "https://github.com/seth-gantz/Rigtune")
        verify(!find("aboutNotices").visible)
        mouseClick(find("aboutNoticesButton"))
        tryVerify(() => find("aboutNotices").visible)
        for (const part of ["RigTune", "Qt 6", "Lucide", "ISC License", "inferno", "CC0"])
            verify(app.noticesText.indexOf(part) >= 0, part)
        compare(app.noticesText.indexOf("ASIO") >= 0, app.asioBuilt)
        compare(find("aboutAsio").visible, app.asioBuilt)
        compare(app.noticesText.indexOf("Open Sound Meter"), -1)
        wait(200)
        snap("about-notices")
        keyClick(Qt.Key_Escape)
    }

    function test_osmSession() {
        app.setup.close()
        tryVerify(() => !app.setup.open)
        verify(app.session.open(Qt.resolvedUrl("../fixtures/osm-1.5.2/session.osm")))
        tryCompare(app.traces, "count", 10)
        waitForPolish(window)
        const panel = find("tracesPanel")
        const groups = findAll(panel, "traceGroup", []).filter(label => label.visible)
        compare(groups.length, 2, "both members of the group")
        for (const label of groups)
            compare(label.text, "Fixture group")
        // in full where the row has room (on the live trace ELC's, not
        // on the snapshot's, which has a quality badge too)
        const elc = findAll(panel, "traceName", []).find(label => label.text === "ELC")
        verify(elc, "ELC")
        const elcGroup = findAll(elc.parent, "traceGroup", [])[0]
        tryVerify(() => !elcGroup.truncated, 1000, "\"Fixture group\" is not cut short: " + fit(elcGroup))
        compare(findAll(panel, "traceGroupSeparator", []).filter(label => label.visible).length, 2)

        const badges = findAll(panel, "qualityBadge", []).filter(badge => badge.visible)
        verify(badges.length > 0, "the snapshots have theirs")
        for (const badge of badges)
            verify(badge.hasContent, "a badge with nothing to show is hidden")
        // the weighting curve, a stopped measurement with no data yet
        for (const name of ["Weighting A", "Fixture measurement"]) {
            const label = findAll(panel, "traceName", []).find(label => label.text === name)
            verify(label, name)
            compare(findAll(label.parent, "qualityBadge", [])[0].visible, false, name + " has no badge")
        }

        // closing with unsaved changes asks first (PARITY.md §1, §16.4),
        // unless the session comes back by itself at the next start
        const restores = app.session.restoreLastSession
        app.session.restoreLastSession = false
        app.traces.rename(0, "Renamed")
        verify(app.session.modified)
        window.close()
        const unsaved = find("unsavedDialog")
        tryVerify(() => unsaved.opened)
        verify(window.visible, "the window stays open while it asks")
        mouseClick(findAll(unsaved.footer, "", []).find(item => item.text === "Cancel"))
        tryVerify(() => !unsaved.opened)
        verify(window.visible, "Cancel keeps it open")
        verify(app.session.modified)
        app.session.restoreLastSession = restores
    }

    // Calibrate SPL (§16.2, D68) from Setup's "Measure level and spectrum
    // only", then the SPL panel (§7): the dialog over the sheet, a steady
    // reading (the mic's own pink noise stands in for the calibrator),
    // Calibrate as one undo step, and the panel's tiles in dB SPL.
    function test_splPanel() {
        click("setupMeasureOnly")
        app.setup.deviceId = harness.deviceId
        click("setupNext")
        showInput(0)
        chooseInputs(1, -1)
        click("setupNext")
        compare(app.setup.step, 3)
        tryVerify(() => !app.setup.listening, 4000)
        verify(!app.spl.calibrated)

        click("setupCalibrate")
        const dialog = find("calibrateSplDialog")
        tryVerify(() => dialog.opened, 2000, "the dialog opens over Setup")
        verify(dialog.title.startsWith("Calibrate SPL — "), dialog.title)
        verify(dialog.title.endsWith(" (In 2)"), dialog.title)
        verify(app.traces.measuring, "the dialog starts the measurement")
        click("calibrator94")
        compare(app.spl.calibratorLevel, 94)
        verify(!find("calibrateButton").enabled, "not before 2 s of steady level")
        tryVerify(() => app.spl.steady, 8000, "a steady reading")
        verify(find("calibrationReading").text.endsWith(" dBFS"), find("calibrationReading").text)
        compare(find("calibrationSteady").text, "steady")
        snap("calibrate-spl")
        click("calibrateButton")
        tryVerify(() => !dialog.opened)
        verify(app.spl.calibrated)
        verify(app.undo.undoText.startsWith("Undo Calibrate SPL of '"), app.undo.undoText)

        click("setupNext")
        compare(app.setup.step, 5)
        click("setupNext")
        tryVerify(() => !app.setup.open)
        compare(app.layout.layout, LayoutViewModel.RtaSpl)
        verify(!app.banners.contains("spl"), "no dBFS banner once calibrated")

        // §7's tiles, read in dB SPL now
        const titles = ["LAeq 10 min", "LA Fast", "LCpeak Fast (max)", "LCeq 10 min"]
        for (let i = 0; i < titles.length; ++i) {
            const tile = shown("splTile" + i)
            compare(tile.title, titles[i])
            compare(tile.unit, "dB SPL")
        }
        tryVerify(() => shown("splTile1").valueText !== "—", 2000, "LA Fast has a value")
        compare(shown("splLevel").unit, "dB SPL")

        // a tile's popover changes what it shows
        click("splTile1")
        const quantity = find("splQuantity")
        tryVerify(() => quantity.visible, 2000, "the popover")
        snap("spl-tile-popover")
        keyClick(Qt.Key_Escape)
        tryVerify(() => !quantity.visible)

        // undo: back to dBFS, and the banner offers Calibrate SPL…
        app.undo.undo()
        verify(!app.spl.calibrated)
        compare(shown("splTile1").unit, "dBFS")
        compare(shown("splLevel").unit, "dBFS")
        verify(app.banners.contains("spl"))
        wait(1500)
        snap("spl-panel")
    }

    // Presets (§13, D69): the Inspector's analysis preset row, saving
    // through the name dialog, a saved layout in the layout picker that
    // puts the plots' settings and the frequency range back, and Manage
    // presets.
    function test_presets() {
        click("setupMeasureOnly")
        app.setup.deviceId = harness.deviceId
        click("setupNext")
        showInput(0)
        chooseInputs(1, -1)
        click("setupNext")
        tryVerify(() => !app.setup.listening, 4000)
        click("setupNext")
        click("setupNext")
        tryVerify(() => !app.setup.open)

        // OSM's defaults are "Default"
        const button = shown("analysisPreset")
        compare(button.text, "Default")
        // the docked Inspector's menu (the overlay has one too)
        const menu = findChild(button, "analysisPresetMenu")
        click("analysisPreset")
        tryVerify(() => menu.opened, 2000, "the preset menu")
        mouseClick(findChild(menu, "saveAnalysisPreset"))
        const nameDialog = find("presetNameDialog")
        tryVerify(() => nameDialog.opened, 2000, "the name dialog")
        const field = find("presetNameField")
        compare(field.text, "Analysis")
        field.text = "default"
        verify(!find("presetNameOk").enabled, "a built-in name")
        field.text = "Quick look"
        snap("preset-name")
        click("presetNameOk")
        tryVerify(() => !nameDialog.opened)
        compare(button.text, "Quick look")
        compare(app.presets.analysisNames, ["Default", "Quick look"])

        // smoothing is part of it too: either makes it Custom
        app.layout.smoothing = 1
        compare(button.text, "Custom")
        app.layout.smoothing = 3
        compare(button.text, "Quick look")
        app.traces.current.measurement.window = 3
        app.layout.smoothing = 1
        compare(button.text, "Custom")
        click("analysisPreset")
        tryVerify(() => menu.opened, 2000, "the preset menu")
        const right = menu.contentItem.mapToItem(null, menu.contentItem.width + menu.rightPadding, 0).x
        verify(Math.abs(right - button.mapToItem(null, button.width, 0).x) < 1,
               "right edges aligned: menu " + right + ", button " + button.mapToItem(null, button.width, 0).x
               + ", menu width " + menu.width + ", window " + window.width + " (" + window.font.family + ")")
        compare(menu.itemAt(1).text, "Quick look")
        snap("analysis-preset-menu")
        mouseClick(menu.itemAt(1))
        tryVerify(() => !menu.opened)
        compare(button.text, "Quick look")
        compare(app.layout.smoothing, 3)
        compare(app.traces.current.measurement.window, 1)   // Hann
        compare(app.undo.undoText, "Undo Load analysis preset 'Quick look'")

        // a layout preset keeps the plots' settings and ranges
        const axis = find("sharedAxis")
        axis.setRange(100, 1000)
        const rtaAxis = findChild(shown("plotSlot0"), "valueAxis")
        verify(rtaAxis, "the RTA plot's value axis")
        rtaAxis.setRange(-90, -30)
        shown("plotSlot0").rtaStyle = FrequencyPlot.RtaBars
        shown("plotSlot0").showPeaks = true
        app.commands.trigger("view.saveLayout")
        tryVerify(() => nameDialog.opened, 2000, "the name dialog")
        compare(field.text, "RTA + SPL (2)")
        field.text = "Gig"
        keyClick(Qt.Key_Return)
        tryVerify(() => !nameDialog.opened)
        const picker = shown("layoutPicker")
        compare(picker.displayText, "Gig")

        app.layout.layout = LayoutViewModel.TransferFunction
        axis.reset()
        compare(picker.displayText, "Transfer function")
        compare(picker.count, 7)   // five built-in, Gig, Manage presets…
        picker.activated(5)
        compare(app.layout.presetName, "Gig")
        compare(app.layout.layout, LayoutViewModel.RtaSpl)
        compare(picker.displayText, "Gig")
        tryVerify(() => shown("plotSlot0").rtaStyle === FrequencyPlot.RtaBars, 2000, "the plot's settings")
        verify(shown("plotSlot0").showPeaks)
        tryVerify(() => Math.abs(axis.min - 100) < 1e-6 && Math.abs(axis.max - 1000) < 1e-6, 2000,
                  "the frequency range")
        const restoredAxis = findChild(shown("plotSlot0"), "valueAxis")
        tryVerify(() => restoredAxis.min === -90 && restoredAxis.max === -30, 2000, "the RTA plot's range")
        verify(!app.undo.undoText.includes("Gig"), "layouts are not undone (D14)")

        // Manage presets from the picker's last entry, on the Layouts tab
        picker.activated(picker.count - 1)
        const manage = find("managePresetsDialog")
        tryVerify(() => manage.opened, 2000, "Manage presets")
        compare(manage.kind, PresetsViewModel.Layout)
        compare(picker.displayText, "Gig", "the picker shows the layout again")
        compare(manage.selected, "Gig")
        click("duplicatePreset")
        tryCompare(manage, "selected", "Gig copy")
        compare(app.presets.layoutNames, ["Gig", "Gig copy"])
        snap("manage-presets")
        click("deletePreset")
        click("confirmDeletePreset")
        tryCompare(app.presets, "layoutNames", ["Gig"])
        keyClick(Qt.Key_Escape)
        tryVerify(() => !manage.opened)
    }

    // File ▸ Import and Export (§15, D70): two evenly spaced columns ask
    // which is which; the import is an undo step and the current trace;
    // Export ▸ Snapshot offers its formats; Export ▸ Plot image writes the
    // plots at twice their size, the legend shown only in the image. The
    // file dialogs are the platform's, so the test calls what they call.
    function test_importExport() {
        app.setup.close()
        tryVerify(() => !app.setup.open)
        verify(!app.commands.isEnabled("file.exportSnapshot"), "no snapshot yet")

        const file = harness.writeFile("bins.txt", "0\t-50\n2.9\t-3\n5.8\t-2\n8.7\t-1\n")
        compare(app.importExport.importFile(file), -1, "it asks first")
        const dialog = find("importColumnsDialog")
        tryVerify(() => dialog.opened, 2000, "Which column is which?")
        compare(dialog.title, "Which column is which?")
        verify(find("importAsTransfer").checked, "a transfer function by default")
        const values = find("importPreview").children.filter(item => item.text !== undefined).map(item => item.text)
        compare(values, ["0", "-50", "2.9", "-3", "5.8", "-2", "8.7", "-1"])
        snap("import-columns")
        click("importAsImpulse")
        click("importColumnsOk")
        tryVerify(() => !dialog.opened)
        tryCompare(app.traces, "count", 1)
        compare(app.traces.current.name, "bins.txt")
        compare(app.undo.undoText, "Undo Add 'bins.txt'")

        // an impulse response: the session format and WAV
        verify(app.commands.isEnabled("file.exportSnapshot"))
        compare(app.importExport.exportFormats(app.traces.currentIndex).map(format => format.suffix), ["osm", "wav"])
        waitForPolish(window)
        verify(shown("exportSnapshot").enabled, "the Inspector's Export…")

        // a transfer function (log-spaced, so no question) to draw
        let rows = "Frequency\tMagnitude\tPhase\tCoherence\n"
        for (let i = 0; i <= 120; ++i) {
            const f = 20 * Math.pow(1000, i / 120)
            rows += f.toFixed(2) + "\t" + (4 * Math.sin(i / 12)).toFixed(2) + "\t"
                    + (170 * Math.sin(i / 20)).toFixed(1) + "\t0.98\n"
        }
        compare(app.importExport.importFile(harness.writeFile("Speaker.txt", rows)), 1)
        tryCompare(app.traces, "count", 2)
        compare(app.importExport.exportFormats(1).map(format => format.suffix), ["osm", "cal", "txt", "csv", "frd"])

        // the plot image: twice the plot area, the legend only while grabbed
        const stack = find("plotStack")
        const area = find("plotArea")
        const legend = find("imageLegend")
        verify(!legend.visible)
        const image = harness.file("plots.png")
        // the pointer's crosshair isn't in the image, and comes back
        const axis = find("sharedAxis")
        axis.crosshairPinned = false
        axis.crosshair = 3000
        stack.saveImage(image)
        verify(legend.visible, "the legend while the plots are grabbed")
        verify(isNaN(axis.crosshair), "no hover crosshair in the image")
        tryVerify(() => !stack.capturing, 5000, "the image is written")
        verify(!legend.visible)
        // back where it was, or where the pointer is when it is over the
        // plots (an earlier function can leave it there)
        verify(!isNaN(axis.crosshair), "the pointer's crosshair is back")
        const size = harness.imageSize(image)
        compare(size.width, Math.round(area.width * 2))
        compare(size.height, Math.round(area.height * 2))
        // a pinned one stays, its readout on the right of the legend
        axis.crosshair = 100
        axis.crosshairPinned = true
        if (harness.screenshots !== "")
            stack.saveImage(Qt.resolvedUrl("file://" + harness.screenshots + "/plot-image.png"))
        else
            stack.saveImage(image)
        compare(axis.crosshair, 100)
        const readout = find("readout")
        verify(readout.x > legend.x + legend.width,
               "the readout clears the legend: readout at " + readout.x + ", legend " + legend.x + " + "
               + legend.width + ", plot area " + area.width + " (" + window.font.family + ")")
        tryVerify(() => !stack.capturing, 5000)
    }

    // DESIGN.md §17.2, PLAN.md §4.2: with accessibility on, as a screen
    // reader turns it on, no control in Setup, the workspace or a dialog
    // lacks a role or a name; and the banner area announces.
    // The settings OSM's chart properties had (PARITY.md §5, D74): phase
    // rotation, the coherence threshold, the spectrogram's colours and
    // pause, the level plot's metric and pause, Set range… with exact
    // numbers, and pinch zoom; layout presets keep the new settings.
    function test_plotSettings() {
        harness.setAccessibilityActive(true)
        try {
            plotSettings()
        } finally {
            harness.setAccessibilityActive(false)
        }
    }
    function plotSettings() {
        unnamedCount = 0
        app.setup.close()
        tryVerify(() => !app.setup.open)
        verify(app.traces.newMeasurement() >= 0)
        app.layout.customPlots = [LayoutViewModel.Phase, LayoutViewModel.Coherence,
                                  LayoutViewModel.SpectrogramPlot, LayoutViewModel.LevelOverTime]
        app.layout.layout = LayoutViewModel.Custom
        waitForPolish(window)
        const slots = [0, 1, 2, 3].map(i => find("plotSlot" + i))
        compare(slots.map(s => s.plotType), [LayoutViewModel.Phase, LayoutViewModel.Coherence,
                                             LayoutViewModel.SpectrogramPlot, LayoutViewModel.LevelOverTime])
        // "Press Start" stays clear of every plot's header row, where [⋯]
        // is (D83). Centred, it covered the third plot's [⋯] when the
        // plot's name was wide, as in DejaVu Sans on Ubuntu.
        const card = find("emptyState")
        verify(card.visible)
        const cardTop = card.mapToItem(null, 0, 0).y
        for (const s of slots) {
            const header = findChild(s, "plotSettingsButton").mapToItem(null, 0, 0).y
            verify(cardTop + card.height <= header || cardTop >= header + 26,
                   "the empty state clears the header of " + s.objectName)
        }
        const settingsOf = (slot) => {
            const popup = findChild(slot, "plotSettings")
            mouseClick(findChild(slot, "plotSettingsButton"))
            tryVerify(() => popup.opened, 1000, "the plot's settings")
            waitForPolish(window)
            return popup
        }
        const closeSettings = (popup) => {
            keyClick(Qt.Key_Escape)
            tryVerify(() => !popup.opened, 1000)
        }

        // phase rotation: the arrow keys step 15°
        let popup = settingsOf(slots[0])
        const rotation = findChild(popup, "phaseRotation")
        verify(rotation.visible)
        rotation.forceActiveFocus()
        keyClick(Qt.Key_Up)
        keyClick(Qt.Key_Up)
        compare(slots[0].phaseRotation, 30)
        compare(findChild(slots[0], "frequencyPlot").phaseRotation, 30)
        verify(!findChild(popup, "spectrogramPause").visible)
        noUnnamed("phase settings")
        snap("plot-settings-phase")
        closeSettings(popup)

        // the coherence threshold: the plot's line, and the fade elsewhere
        popup = settingsOf(slots[1])
        const threshold = findChild(popup, "coherenceThreshold")
        verify(threshold.visible)
        compare(threshold.value, 70)
        threshold.forceActiveFocus()
        keyClick(Qt.Key_Down)
        compare(slots[1].coherenceThreshold, 0.65)
        compare(findChild(slots[1], "frequencyPlot").coherenceThreshold, 0.65)
        closeSettings(popup)

        // the spectrogram has settings now: its colours, and Pause
        popup = settingsOf(slots[2])
        const spectrogram = findChild(slots[2], "spectrogram")
        const from = findChild(popup, "spectrogramMin")
        verify(from.visible)
        from.forceActiveFocus()
        keyClick(Qt.Key_Down)
        compare(slots[2].spectrogramMinDb, -95)
        compare(spectrogram.minDb, -95)
        compare(findChild(popup, "spectrogramMax").from, -85, "at least 10 dB apart")
        verify(!findChild(popup, "setRange").visible, "its range is its colours")
        mouseClick(findChild(popup, "spectrogramPause"))
        verify(spectrogram.paused)
        compare(slots[2].frame.title, "Spectrogram, paused")
        noUnnamed("spectrogram settings")
        snap("plot-settings-spectrogram")
        closeSettings(popup)

        // level over time: weighting and time, RMS or peak, Pause, in its title
        popup = settingsOf(slots[3])
        const level = findChild(slots[3], "timePlot")
        compare(slots[3].frame.title, "Level over time (LA Slow)")
        const metric = findChild(popup, "levelMetric")
        metric.forceActiveFocus()
        keyClick(Qt.Key_Down)
        compare(level.levelTime, TimePlot.Fast)
        compare(level.levelCurve, TimePlot.CurveA)
        mouseClick(findChild(popup, "levelPause"))
        verify(level.levelPaused)
        compare(slots[3].frame.title, "Level over time (LA Fast), paused")
        noUnnamed("level settings")
        closeSettings(popup)

        // Set range…: exact numbers; text that is not a number changes nothing
        const axis = find("sharedAxis")
        const phaseAxis = slots[0].frame.yAxis
        const typeInto = (field, text) => {
            mouseClick(field)
            field.selectAll()
            for (const c of text)
                keyClick(c)
        }
        popup = settingsOf(slots[0])
        mouseClick(findChild(popup, "setRange"))
        const dialog = findChild(slots[0], "rangeDialog")
        tryVerify(() => dialog.opened, 1000, "Set range")
        compare(findChild(dialog, "rangeXFrom").text, String(Math.round(axis.min * 100) / 100))
        typeInto(findChild(dialog, "rangeXFrom"), "100")
        typeInto(findChild(dialog, "rangeXTo"), "1000")
        typeInto(findChild(dialog, "rangeYFrom"), "-90")
        typeInto(findChild(dialog, "rangeYTo"), "90")
        noUnnamed("Set range")
        snap("set-range")
        mouseClick(dialog.standardButton(Dialog.Ok))
        tryVerify(() => !dialog.opened)
        compare(axis.min, 100)
        compare(axis.max, 1000)
        compare(phaseAxis.min, -90)
        compare(phaseAxis.max, 90)
        dialog.open()
        tryVerify(() => dialog.opened)
        typeInto(findChild(dialog, "rangeXFrom"), "abc")
        typeInto(findChild(dialog, "rangeYTo"), "45")
        mouseClick(dialog.standardButton(Dialog.Ok))
        tryVerify(() => !dialog.opened)
        compare([axis.min, axis.max], [100, 1000], "the frequency range stays")
        compare(phaseAxis.max, 45)

        // a two-finger pinch zooms in around the fingers: the frequency
        // between them stays within 2 px of where it was (a pixel of
        // rounding on each finger's touch point)
        const plot = findChild(slots[0], "frequencyPlot")
        const cx = plot.width / 2, cy = plot.height / 2
        const centre = axis.toFrequency(cx, plot.width)
        const span = Math.log(axis.max / axis.min)
        const touch = touchEvent(plot)
        touch.press(0, plot, cx - 30, cy).press(1, plot, cx + 30, cy).commit()
        for (let step = 1; step <= 6; ++step) {
            touch.move(0, plot, cx - 30 - 12 * step, cy).move(1, plot, cx + 30 + 12 * step, cy).commit()
            wait(20)
        }
        touch.release(0, plot, cx - 102, cy).release(1, plot, cx + 102, cy).commit()
        verify(Math.log(axis.max / axis.min) < span * 0.6, "zoomed in: " + axis.min + "–" + axis.max)
        verify(Math.abs(axis.toPosition(centre, plot.width) - cx) <= 2, "around the fingers")

        // the wheel zooms the frequency around the pointer, Shift+wheel the
        // Y axis; a double-click puts both back. The frequency under the
        // pointer stays within 1 px (the zoom keeps it exactly; 1 px allows
        // for the pointer's position rounding to a whole pixel).
        const wx = plot.width / 3
        const under = axis.toFrequency(wx, plot.width)
        const wheelSpan = Math.log(axis.max / axis.min)
        mouseWheel(plot, wx, cy, 0, 120)
        verify(Math.log(axis.max / axis.min) < wheelSpan, "the wheel zooms in")
        verify(Math.abs(axis.toPosition(under, plot.width) - wx) <= 1, "around the pointer")
        mouseWheel(plot, wx, cy, 0, -240)
        verify(Math.log(axis.max / axis.min) > wheelSpan, "and out")
        const ySpan = phaseAxis.max - phaseAxis.min
        mouseWheel(plot, wx, cy, 0, 120, Qt.NoButton, Qt.ShiftModifier)
        verify(phaseAxis.max - phaseAxis.min < ySpan, "Shift+wheel zooms the Y axis")
        mouseDoubleClickSequence(plot, wx, cy)
        compare([axis.min, axis.max], [20, 20000], "a double-click resets the frequency range")
        compare([phaseAxis.min, phaseAxis.max], [phaseAxis.defaultMin, phaseAxis.defaultMax], "and the Y range")
        verify(!axis.crosshairPinned, "its two clicks leave the crosshair as it was")
        mouseClick(plot, wx, cy)
        verify(axis.crosshairPinned)
        const pinned = axis.crosshair
        mouseDoubleClickSequence(plot, plot.width / 2, cy)
        verify(axis.crosshairPinned, "pinned before, pinned after")
        compare(axis.crosshair, pinned, "where it was")
        mouseClick(plot, wx, cy)
        verify(!axis.crosshairPinned)

        // layout presets keep the new settings, and ignore values out of range
        const state = slots[0].viewState()
        compare(state.phaseRotation, 30)
        slots[0].phaseRotation = 0
        slots[0].applyViewState(state)
        compare(slots[0].phaseRotation, 30)
        slots[0].applyViewState({type: LayoutViewModel.Phase, phaseRotation: 400, coherenceThreshold: 2})
        compare(slots[0].phaseRotation, 30)
        compare(slots[0].coherenceThreshold, 0.7)
        const spectrogramState = slots[2].viewState()
        compare([spectrogramState.spectrogramMinDb, spectrogramState.spectrogramMaxDb], [-95, 10])
        slots[2].applyViewState({type: LayoutViewModel.SpectrogramPlot, spectrogramMinDb: 5, spectrogramMaxDb: 10})
        compare(slots[2].spectrogramMinDb, -95, "closer than 10 dB to the top: kept")
        const levelState = slots[3].viewState()
        compare([levelState.levelCurve, levelState.levelTime, levelState.levelPeak],
                [TimePlot.CurveA, TimePlot.Fast, false])

        // every other plot type's settings are named too
        app.layout.customPlots = [LayoutViewModel.Magnitude, LayoutViewModel.Rta, LayoutViewModel.GroupDelay,
                                  LayoutViewModel.ImpulseResponse]
        waitForPolish(window)
        for (let i = 0; i < 4; ++i) {
            popup = settingsOf(find("plotSlot" + i))
            noUnnamed("plot " + i + "'s settings")
            closeSettings(popup)
        }
        app.layout.customPlots = [LayoutViewModel.StepResponse]
        waitForPolish(window)
        popup = settingsOf(find("plotSlot0"))
        noUnnamed("step response settings")
        closeSettings(popup)
        compare(unnamedCount, 0, "controls without a role or name (logged above)")
    }

    function test_accessibleNames() {
        harness.setAccessibilityActive(true)
        try {
            accessibleNames()
        } finally {
            harness.setAccessibilityActive(false)
        }
        fieldOutlines()
    }
    // D60, D71: the app's style gives fields, spin boxes, and check and
    // radio boxes the 3:1 outline (the colour itself: check_contrast.py)
    function fieldOutlines() {
        const outline = (item) => {
            if (item.indicator)
                return item.indicator.border.color
            return item.background.border.color
        }
        for (const type of ["TextField", "TextArea", "SpinBox", "CheckBox { text: \"x\" }",
                            "RadioButton { text: \"x\" }"]) {
            const qml = "import QtQuick.Controls; " + (type.indexOf("{") < 0 ? type + " {}" : type)
            const control = Qt.createQmlObject(qml, window.contentItem, "fieldOutlines")
            waitForPolish(control)
            verify(Qt.colorEqual(outline(control), Theme.fieldOutline), type + "'s outline is fieldOutline")
            control.destroy()
        }
    }
    function noUnnamed(where) {
        waitForPolish(window)
        const found = harness.unnamedControls(window)
        for (const line of found)
            console.log("unnamed, " + where + ": " + line)
        unnamedCount += found.length
    }
    property int unnamedCount: 0
    function accessibleNames() {
        unnamedCount = 0
        noUnnamed("Setup ⓪")
        click("setupTune")
        app.setup.deviceId = harness.deviceId
        noUnnamed("Setup ①")
        click("setupNext")
        showInput(0)
        noUnnamed("Setup ②")
        chooseInputs(1, 0)
        click("setupNext")
        tryVerify(() => !app.setup.listening, 4000)
        tryVerify(() => app.generator.playing, 1000)
        noUnnamed("Setup ③")
        click("setupNext")
        tryVerify(() => !app.setup.finding, 12000, "the delay is found")
        noUnnamed("Setup ④")
        click("setupNext")
        noUnnamed("Setup ⑤")
        click("setupNext")
        tryVerify(() => !app.setup.open)
        noUnnamed("workspace")
        app.inspectorAdvancedOpen = true
        noUnnamed("Inspector, advanced")
        // the plots read as a summary (§17.2), the crosshair included
        const plots = find("plotColumn")
        find("sharedAxis").crosshair = 1250
        verify(/^Magnitude.* plots?, 1 trace, 20 hertz to 20 kilohertz, crosshair at 1\.25 kilohertz$/.test(plots.Accessible.name),
               plots.Accessible.name)

        // the popovers and menus, each opened by its control's name; the
        // signal's controls show while it is off
        verify(app.commands.trigger("signal.toggle"))
        tryVerify(() => named("Signal settings") !== null, 3000, "the signal's controls")
        // the banner area's live region (§17.2) said so
        compare(harness.announcements().slice(-1)[0], "Test signal off")
        for (const name of ["Colour of Measurement 1", "More actions for Measurement 1", "New",
                            "Signal settings", "Settings of this plot", "Plots",
                            "Analysis preset: Default", "Search"])
            openByName(name)
        // the sine's own settings, with the octave steps
        const signalType = app.generator.type
        app.generator.type = 2
        openByName("Signal settings", () => {
            const up = find("octaveUp")
            verify(up && up.visible, "Octave up")
            snap("signal-settings-sine")
            const before = app.generator.frequency
            mouseClick(up)
            compare(app.generator.frequency, before * 2)
            mouseClick(find("octaveDown"))
            compare(app.generator.frequency, before)
        })
        app.generator.type = signalType
        openByName("Settings of this plot", () => {
            mouseClick(named("Show values table"))
            keyClick(Qt.Key_Escape)
            noUnnamed("values table")
            openByName("Settings of this plot", () => mouseClick(named("Show values table")))
        })

        const snapshot = app.traces.storeSnapshot(0)
        verify(snapshot >= 0)
        app.traces.select(snapshot)
        noUnnamed("snapshot Inspector")
        app.traces.selectAll()
        verify(app.commands.trigger("measure.compare"))
        noUnnamed("Compare")
        app.compare.done()
        for (let layout = 0; layout < 5; ++layout) {
            verify(app.commands.trigger("view.layout." + layout))
            noUnnamed("layout " + layout)
        }
        app.layout.layout = LayoutViewModel.RtaSpl
        tryVerify(() => find("splTile0") !== null && find("splTile0").visible, 2000, "the SPL panel")
        // its name holds the live reading, so the tile itself
        openItem(find("splTile0"), "SPL tile")
        // the uncalibrated SPL's banner was announced
        verify(app.banners.contains("spl"))
        verify(Array.from(harness.announcements()).indexOf(app.banners.text) >= 0, "the SPL banner announced")

        // the dialogs (saving an analysis preset needs the measurement)
        app.traces.select(0)
        for (const id of ["app.palette", "help.shortcuts", "help.about", "help.wavelength", "edit.preferences",
                          "measure.calibrate", "presets.manage", "presets.saveAnalysis"]) {
            verify(app.commands.trigger(id), id)
            waitForPolish(window)
            wait(200)
            noUnnamed(id)
            keyClick(Qt.Key_Escape)
            wait(200)
        }
        // the calculator converts while typing, and leaves the typed field alone
        verify(app.commands.trigger("help.wavelength"))
        tryVerify(() => find("wavelengthDialog").opened)
        const typed = find("wavelengthField0")
        mouseClick(typed)
        typed.selectAll()
        for (const key of [Qt.Key_1, Qt.Key_0, Qt.Key_0, Qt.Key_Period])
            keyClick(key)
        compare(typed.text, "100.")
        compare(find("wavelengthField1").text, "10")
        compare(find("wavelengthField2").text, app.appearance.metricUnits ? "3.43" : "11.25")
        snap("wavelength-calculator")
        keyClick(Qt.Key_Tab)
        compare(typed.text, "100")
        keyClick(Qt.Key_Escape)
        tryVerify(() => !find("wavelengthDialog").opened)
        compare(app.importExport.importFile(harness.writeFile("a11y.txt", "0\t-50\n2.9\t-3\n5.8\t-2\n")), -1)
        tryVerify(() => find("importColumnsDialog").opened)
        noUnnamed("Which column is which?")
        keyClick(Qt.Key_Escape)

        // the menu bar's menus
        for (const title of ["File", "Edit", "Measure", "Signal", "View", "Help"]) {
            const item = named(title)
            if (!item) {
                console.log("no menu", title)
                continue
            }
            openByName(title)
        }
        compare(unnamedCount, 0, "controls without a role or name (logged above)")
    }
    function named(name) {
        return harness.accessibleItem(window, name)
    }
    // clicks the control called `name`, checks what it opens, runs
    // `inside` if given, then Esc
    function openByName(name, inside) {
        waitForPolish(window)
        const item = named(name)
        verify(item, "a control called " + name)
        openItem(item, name, inside)
    }
    function openItem(item, name, inside) {
        mouseClick(item)
        wait(250)
        noUnnamed(name)
        if (inside)
            inside()
        keyClick(Qt.Key_Escape)
        wait(200)
    }

    // Setup and the main actions with the keyboard alone (PLAN §3.2,
    // DESIGN §17.1): Tab, arrows, Space, Return, G, F6 and the shortcuts.
    function test_keyboardOnly() {
        // ⓪ the first choice has the focus
        verify(shown("setupTune").activeFocus, "Tune a sound system has the focus")
        keyClick(Qt.Key_Return)
        compare(app.setup.step, 1)

        // ① with a Driver row (the computer's own backend has an input, as
        // on macOS runners), the simulated interface's backend first; the
        // tests add it after the computer's own
        if (app.setup.drivers.length > 1) {
            tabTo("setupDriver")
            ringAround(find("setupDriver"), "the driver list")
            for (let i = 0; i < 6 && app.setup.driver !== "Simulated"; ++i)
                keyClick(Qt.Key_Down)
            compare(app.setup.driver, "Simulated")
        }
        // the simulated interface is the last device in the list
        tabTo("setupDevice")
        ringAround(find("setupDevice"), "the interface list")
        for (let i = 0; i < 12 && app.setup.deviceId !== harness.deviceId; ++i)
            keyClick(Qt.Key_Down)
        compare(app.setup.deviceId, harness.deviceId)
        tabTo("setupNext")
        keyClick(Qt.Key_Space)
        compare(app.setup.step, 2)

        // ② Mic on In 2, Reference on In 1 (the rows come with the meters)
        tryVerify(() => find("setupReference0") !== null, 2000, "the inputs are listed")
        tabTo("setupMic1")
        ringAround(find("setupMic1"), "the mic choice")
        keyClick(Qt.Key_Space)
        tabTo("setupReference0")
        keyClick(Qt.Key_Space)
        compare(app.setup.micChannel, 1)
        compare(app.setup.referenceChannel, 0)
        tabTo("setupNext")
        keyClick(Qt.Key_Space)
        compare(app.setup.step, 3)

        // ③ Louder from the keyboard, and G stops and restarts the signal
        tryVerify(() => app.generator.playing, 4000)
        tabTo("setupLouder")
        for (let i = 0; i < 7; ++i)
            keyClick(Qt.Key_Space)
        compare(app.generator.level, -19)
        keyClick(Qt.Key_G)
        verify(!app.generator.playing, "G stops the signal")
        keyClick(Qt.Key_G)
        verify(app.generator.playing, "G plays it again")
        tryVerify(() => !app.generator.fading, 3000)
        wait(1300)
        compare(app.setup.micStatus, SetupViewModel.Good)
        tabTo("setupNext")
        keyClick(Qt.Key_Space)

        // ④ and ⑤
        compare(app.setup.step, 4)
        tryVerify(() => !app.setup.finding, 12000)
        verify(Math.abs(app.setup.delaySamples - 48) <= 1, "delay " + app.setup.delaySamples)
        tabTo("setupNext")
        keyClick(Qt.Key_Space)
        compare(app.setup.step, 5)
        tabTo("setupNext")
        keyClick(Qt.Key_Space)
        tryVerify(() => !app.setup.open)
        verify(app.traces.measuring)

        // the workspace: Space starts and stops, S stores a snapshot
        tryVerify(() => find("setupNext") === null, 2000)
        keyClick(Qt.Key_Space)
        tryVerify(() => !app.traces.measuring, 1000, "Space stops")
        keyClick(Qt.Key_Space)
        tryVerify(() => app.traces.measuring, 1000, "Space starts")
        keyClick(Qt.Key_S)
        compare(app.traces.snapshotCount, 1)

        // F6 walks the regions: toolbar, Traces, plots, Inspector, status bar
        const regions = ["toolbar", "tracesPanel", "plotStack", "inspector", "statusBar"]
        const visited = []
        for (let i = 0; i < regions.length; ++i) {
            keyClick(Qt.Key_F6)
            const focus = window.activeFocusItem
            verify(focus, "F6 gives the focus to a region")
            const region = regions.find(r => isInside(focus, find(r)))
            verify(region !== undefined, "focus in a region: " + focus)
            visited.push(region)
            ringAround(ringedItem(focus), region)
            if (region === "tracesPanel" || region === "plotStack")
                snap("focus-ring-" + region)
        }
        compare(visited.slice().sort(), regions.slice().sort(), "F6 reaches every region once")
        // a mouse press hides the ring until the next key
        const tracesPanel = find("tracesPanel")
        mouseClick(tracesPanel, tracesPanel.width / 2, tracesPanel.height - 4)
        tryVerify(() => !find("focusRing").visible, 1000, "the mouse hides the ring")

        // Ctrl+K: the palette runs a command; Esc closes it
        keyClick(Qt.Key_K, Qt.ControlModifier)
        const palette = find("commandPalette")
        verify(palette, "the palette")
        tryVerify(() => palette.opened, 2000, "Ctrl+K opens the palette")
        keyClick(Qt.Key_S)
        keyClick(Qt.Key_T)
        keyClick(Qt.Key_O)
        keyClick(Qt.Key_R)
        keyClick(Qt.Key_E)
        keyClick(Qt.Key_Return)
        tryVerify(() => !palette.opened, 2000, "Return runs the command and closes")
        tryCompare(app.traces, "snapshotCount", 2, 2000, "\"store\" ran Store snapshot")

        // D59: at the panel's default width the default names fit, also on
        // the selected row, which shows the delete button too
        app.traces.select(0)
        const names = findAll(find("tracesPanel"), "traceName", [])
        compare(names.length, 3, "a name for each row")
        for (const label of names)
            tryVerify(() => !label.truncated, 1000, "\"" + label.text + "\" is not cut short: "
                      + fit(label))

        // F1: the shortcut sheet; Esc closes it
        keyClick(Qt.Key_F1)
        const sheet = find("shortcutSheet")
        verify(sheet, "the shortcut sheet")
        tryVerify(() => sheet.opened, 2000, "F1 opens the shortcut sheet")
        keyClick(Qt.Key_Escape)
        tryVerify(() => !sheet.opened, 2000, "Esc closes it")

        // Compare (§8, D66): C with two traces selected. While comparing,
        // Esc first cancels a rename or unpins a pinned crosshair, then
        // leaves Compare, before it would narrow the selection.
        app.traces.select(0)
        app.traces.select(1, TracesViewModel.Toggle)
        find("tracesPanel").focusFirst()
        keyClick(Qt.Key_C)
        verify(app.compare.active && app.compare.ready, "C starts Compare")
        keyClick(Qt.Key_F2)
        const editor = window.activeFocusItem
        verify(app.commands.isTextInput(editor), "F2 renames")
        keyClick(Qt.Key_Escape)
        verify(!app.commands.isTextInput(window.activeFocusItem), "Esc cancels the rename")
        verify(app.compare.active, "and Compare stays")
        find("plotStack").focusFirst()
        keyClick(Qt.Key_Right)
        // the difference's plots: below Magnitude, and its phase below Phase
        // (D76), a fifth of the stack each
        compare(app.layout.layout, LayoutViewModel.TransferFunction)
        const stackPlots = find("plotStack").plots
        compare(stackPlots.map(p => p.type),
                [LayoutViewModel.Magnitude, LayoutViewModel.CompareDifference, LayoutViewModel.Phase,
                 LayoutViewModel.CompareDifferencePhase, LayoutViewModel.Coherence])
        compare(stackPlots[1].share, 0.2)
        compare(stackPlots[3].share, 0.2)
        fuzzyCompare(stackPlots.reduce((sum, p) => sum + p.share, 0), 1, 1e-12)
        // the readout's last row is the difference: magnitude and phase
        const readout = find("readout")
        tryVerify(() => readout.visible && readout.rowCount === app.traces.count + 1, 2000,
                  "a row for each trace, dimmed or not, and the difference")
        const last = readout.rows[readout.rowCount - 1]
        compare(last.name, app.compare.differenceTitle)
        compare(last.values.length, 2)
        keyClick(Qt.Key_Return)
        keyClick(Qt.Key_Escape)
        verify(app.compare.active, "Esc unpins the crosshair, and Compare stays")
        keyClick(Qt.Key_Escape)
        verify(!app.compare.active, "the next Esc leaves Compare")
        compare(app.traces.selectionCount, 2, "the selection is kept")
    }
}
