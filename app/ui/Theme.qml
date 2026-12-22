// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton
import QtQuick

// The colour and type tokens of DESIGN.md §9.1, §9.2 and §10.2, for both
// themes. Custom components read these; the Fusion controls get the same
// values through the application palette (Phase 3).
QtObject {
    property bool dark: true

    readonly property color window: dark ? "#121212" : "#f3f3f3"
    readonly property color panel: dark ? "#222222" : "#f3f3f3"
    readonly property color chartSurface: dark ? "#191919" : "#ffffff"
    // text fields, menus, and the fill of check and radio boxes (D60)
    readonly property color field: dark ? "#2a2a2a" : "#ffffff"
    readonly property color textPrimary: dark ? "#efefef" : "#191919"
    readonly property color textSecondary: dark ? "#a6a6a6" : "#5e5e5e"
    readonly property color grid: dark ? "#3a3a3a" : "#e3e3e3"
    readonly property color axis: dark ? "#707070" : "#8a8a8a"
    // the outline of text fields, spin boxes, and check and radio boxes:
    // ≥ 3:1 on the window and the panel (D60, WCAG 1.4.11)
    readonly property color fieldOutline: dark ? "#707070" : "#8a8a8a"
    readonly property color accent: dark ? "#6aabf1" : "#1b64be"
    readonly property color warning: "#fbb315"
    readonly property color warningText: dark ? "#fbb315" : "#a35f00"
    readonly property color critical: dark ? "#dc3c3d" : "#b3261e"
    // critical as text: ≥ 4.5:1 (D71); the dark `critical` is 3.6:1 on the panel
    readonly property color criticalText: dark ? "#f06b6b" : "#b3261e"
    readonly property color good: dark ? "#0aac23" : "#006c10"

    // the trace palette, slots 1 to 8 in order (§9.2); never cycled
    readonly property var traceColors: dark
        ? ["#338ced", "#e76624", "#00a888", "#d28e05", "#e24d8b", "#0aac23", "#9887ef", "#eb6263"]
        : ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]
    readonly property var traceColorNames: ["blue", "orange", "aqua", "yellow", "magenta", "green", "violet", "red"]

    // §10.2, at 100 %
    readonly property int bodySize: 14
    readonly property int headingSize: 12
    readonly property int axisLabelSize: 12
    readonly property int readoutSize: 14

    // §9.4
    readonly property real traceWidth: 2
    readonly property real selectedTraceWidth: 3
}
