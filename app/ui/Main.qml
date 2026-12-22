// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import App.ViewModels
import App.Ui

// The main window (DESIGN.md §2): menu bar, toolbar, Traces panel, plot
// stack, Inspector and status bar; the Setup assistant over it on a first
// launch (§3). Every action goes through `app`'s command registry, so the
// menus, the shortcuts, the palette and the shortcut sheet stay in step.
ApplicationWindow {
    id: window

    required property AppViewModel app

    // D1: below these widths a panel opens as an overlay instead (D54)
    readonly property bool tracesDocked: width >= 1100
    readonly property bool inspectorDocked: width >= 1280
    property bool tracesOverlayOpen: false
    property bool inspectorOverlayOpen: false
    readonly property bool tracesShown: tracesDocked ? app.tracesPanelVisible : tracesOverlayOpen
    readonly property bool inspectorShown: inspectorDocked ? app.inspectorVisible : inspectorOverlayOpen
    // a modal window is open: the workspace's shortcuts stay off
    readonly property bool modalOpen: app.setup.open || dialogs.anyOpen

    width: 1280
    height: 800
    minimumWidth: 960
    minimumHeight: 540
    visible: true
    title: (app.session.modified ? "• " : "") + app.session.title + " — " + app.appName
    color: Theme.window
    font.pixelSize: Theme.bodySize

    // §14: a slider drag or a field's typing is one undo step until the
    // focus moves on.
    onActiveFocusItemChanged: app.undo.endMerge()

    palette {
        window: Theme.panel
        windowText: Theme.textPrimary
        base: Theme.field   // D60
        alternateBase: Theme.window
        text: Theme.textPrimary
        button: Theme.dark ? "#2e2e2e" : "#e6e6e6"
        buttonText: Theme.textPrimary
        brightText: "#ffffff"
        highlight: Theme.accent
        highlightedText: Theme.dark ? "#121212" : "#ffffff"
        toolTipBase: Theme.dark ? "#2e2e2e" : "#ffffff"
        toolTipText: Theme.textPrimary
        placeholderText: Theme.textSecondary
        light: Theme.dark ? "#3a3a3a" : "#ffffff"
        midlight: Theme.dark ? "#333333" : "#ececec"
        mid: Theme.dark ? "#2a2a2a" : "#d0d0d0"
        dark: Theme.dark ? "#101010" : "#a0a0a0"
        shadow: "#000000"
        link: Theme.accent
        disabled.text: Theme.textSecondary
        disabled.windowText: Theme.textSecondary
        disabled.buttonText: Theme.textSecondary
    }

    Binding {
        target: Theme
        property: "dark"
        value: window.app.appearance.dark
    }

    menuBar: AppMenuBar {
        app: window.app
        onOpenRecent: (file) => dialogs.whenSaved(() => window.app.session.open(file))
    }

    header: Toolbar {
        id: toolbar
        objectName: "toolbar"
        app: window.app
        tracesShown: window.tracesShown
        inspectorShown: window.inspectorShown
        onToggleTraces: window.toggleTraces()
        onToggleInspector: window.toggleInspector()
        onRequestManagePresets: (kind) => dialogs.openManagePresets(kind)
    }

    footer: StatusBar {
        id: statusBar
        objectName: "statusBar"
        app: window.app
    }

    // ---- the workspace -------------------------------------------------

    SplitView {
        id: split
        anchors.fill: parent
        orientation: Qt.Horizontal

        handle: Rectangle {
            implicitWidth: 1
            color: SplitHandle.hovered || SplitHandle.pressed ? Theme.accent : Theme.grid
            // a wider grab area than the line
            containmentMask: Item {
                x: -3
                width: 7
                height: split.height
            }
        }

        TracesPanel {
            id: tracesPanel
            objectName: "tracesPanel"
            app: window.app
            visible: window.tracesDocked && window.app.tracesPanelVisible
            SplitView.preferredWidth: 330   // D59
            SplitView.minimumWidth: 240
            SplitView.maximumWidth: 420
            onRequestDelete: (rows) => dialogs.confirmDelete(rows)
        }

        PlotStack {
            id: plotStack
            objectName: "plotStack"
            app: window.app
            modalOpen: window.modalOpen
            SplitView.fillWidth: true
            SplitView.minimumWidth: 320
        }

        Inspector {
            id: inspector
            objectName: "inspector"
            app: window.app
            visible: window.inspectorDocked && window.app.inspectorVisible
            SplitView.preferredWidth: 300
            SplitView.minimumWidth: 240
            SplitView.maximumWidth: 460
            onRequestManagePresets: (kind) => dialogs.openManagePresets(kind)
        }
    }

    // the panels as overlays below the D1 widths
    AppPopup {
        id: tracesOverlay
        accessibleName: qsTr("Traces")
        parent: split
        x: 0
        y: 0
        width: 330   // D59
        height: split.height
        padding: 0
        visible: !window.tracesDocked && window.tracesOverlayOpen
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        onClosed: window.tracesOverlayOpen = false
        background: Rectangle {
            color: Theme.panel
            border.color: Theme.grid
        }
        contentItem: TracesPanel {
            app: window.app
            onRequestDelete: (rows) => dialogs.confirmDelete(rows)
        }
    }
    AppPopup {
        id: inspectorOverlay
        accessibleName: qsTr("Inspector")
        parent: split
        x: split.width - width
        y: 0
        width: 300
        height: split.height
        padding: 0
        visible: !window.inspectorDocked && window.inspectorOverlayOpen
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        onClosed: window.inspectorOverlayOpen = false
        background: Rectangle {
            color: Theme.panel
            border.color: Theme.grid
        }
        contentItem: Inspector {
            app: window.app
            onRequestManagePresets: (kind) => dialogs.openManagePresets(kind)
        }
    }

    function toggleTraces() {
        if (tracesDocked)
            app.tracesPanelVisible = !app.tracesPanelVisible
        else
            tracesOverlayOpen = !tracesOverlayOpen
    }
    function toggleInspector() {
        if (inspectorDocked)
            app.inspectorVisible = !app.inspectorVisible
        else
            inspectorOverlayOpen = !inspectorOverlayOpen
    }

    // ---- keyboard ------------------------------------------------------

    // One Shortcut per command key (§12). Single keys stay off while a text
    // field has focus; Space also while a focused button or list takes it
    // (D55).
    Instantiator {
        model: window.app.commands
        delegate: Shortcut {
            required property var model
            sequences: model.runnable ? model.sequences : []
            context: Qt.ApplicationShortcut
            enabled: model.runnable && !window.modalOpen && (!model.singleKey || window.singleKeysAllowed(model.sequences))
            onActivated: window.app.commands.trigger(model.commandId)
        }
    }

    function singleKeysAllowed(sequences) {
        const item = window.activeFocusItem
        if (window.app.commands.isTextInput(item))
            return false
        if (sequences.indexOf("Space") >= 0)
            return !(item instanceof AbstractButton || item instanceof ComboBox || item instanceof ListView
                     || item instanceof Slider)
        return true
    }

    // F6 / Shift+F6: the next or previous region (§2, §17.1)
    readonly property var regions: [toolbar, tracesPanel, plotStack, inspector, statusBar]
    function focusRegion(step) {
        const shown = regions.filter(r => r.visible)
        let current = shown.findIndex(r => r.activeFocus || isAncestor(r, window.activeFocusItem))
        current = current < 0 ? (step > 0 ? -1 : 0) : current
        const next = shown[(current + step + shown.length) % shown.length]
        next.focusFirst()
    }
    function isAncestor(ancestor, item) {
        for (let i = item; i; i = i.parent) {
            if (i === ancestor)
                return true
        }
        return false
    }
    Shortcut {
        sequence: "F6"
        enabled: !window.modalOpen
        onActivated: window.focusRegion(1)
    }
    Shortcut {
        sequence: "Shift+F6"
        enabled: !window.modalOpen
        onActivated: window.focusRegion(-1)
    }

    // ---- actions the window handles ------------------------------------

    Connections {
        target: window.app
        function onUiAction(id) {
            switch (id) {
            case "app.palette": dialogs.openPalette(); break
            case "help.shortcuts": dialogs.openSheet(); break
            case "help.about": dialogs.openAbout(); break
            case "help.wavelength": dialogs.openWavelength(); break
            case "edit.preferences": dialogs.openPreferences(); break
            case "measure.calibrate": dialogs.openCalibrateSpl(); break
            case "presets.manage": dialogs.openManagePresets(-1); break
            case "presets.saveIo":
                dialogs.askPresetName(PresetsViewModel.Io, qsTr("Save I/O preset"),
                                      (name) => window.app.presets.saveIo(name))
                break
            case "presets.saveAnalysis":
                dialogs.askPresetName(PresetsViewModel.Analysis, qsTr("Save analysis preset"),
                                      (name) => window.app.presets.saveAnalysis(name))
                break
            case "view.saveLayout":
                dialogs.askPresetName(PresetsViewModel.Layout, qsTr("Save layout as preset"),
                                      (name) => window.app.presets.saveLayout(name, plotStack.viewState()))
                break
            case "edit.delete": dialogs.confirmDelete(window.app.traces.selectedRows()); break
            case "edit.rename": window.rename(); break
            case "file.new": dialogs.whenSaved(() => window.app.session.newSession()); break
            case "file.open": dialogs.whenSaved(() => dialogs.openFile()); break
            case "file.saveAs": dialogs.saveFile(null); break
            case "file.exportOsm": dialogs.exportOsm(); break
            case "file.import": dialogs.importFile(); break
            case "file.exportSnapshot": dialogs.exportSnapshot(window.app.traces.currentIndex); break
            case "file.exportImage": dialogs.exportImage((file) => plotStack.saveImage(file)); break
            case "file.quit": window.close(); break
            case "signal.settings": toolbar.openSignalSettings(); break
            case "view.resetView": plotStack.resetView(); break
            case "view.tracesPanel": window.toggleTraces(); break
            case "view.inspector": window.toggleInspector(); break
            }
        }
    }

    function rename() {
        if (tracesDocked && app.tracesPanelVisible) {
            tracesPanel.renameCurrent()
        } else {
            if (tracesDocked)
                app.tracesPanelVisible = true
            else
                tracesOverlayOpen = true
            Qt.callLater(() => (tracesDocked ? tracesPanel : tracesOverlay.contentItem).renameCurrent())
        }
    }

    // ---- dialogs -------------------------------------------------------

    FocusRing {
        host: window
        shown: window.app.appearance.keyboardFocusVisible
    }

    Announcer {
        objectName: "announcer"
        banners: window.app.banners
        status: window.app.status
    }

    Dialogs {
        id: dialogs
        app: window.app
        anchors.fill: parent
    }

    Loader {
        active: window.app.setup.open
        anchors.fill: parent
        sourceComponent: SetupSheet {
            app: window.app
        }
    }

    // Quit asks for a session with a file, or for any session when
    // "Reopen the last session at start" is off: an untitled session
    // otherwise reopens at the next start (D53).
    property bool closeConfirmed: false
    onClosing: (close) => {
        const reopens = app.session.restoreLastSession && app.session.fileUrl.toString() === ""
        if (closeConfirmed || !app.session.modified || reopens)
            return
        close.accepted = false
        dialogs.whenSaved(() => {
            window.closeConfirmed = true
            window.close()
        })
    }

    Component.onCompleted: {
        if (app.session.recoveryAvailable)
            dialogs.openRecovery()
    }
}
