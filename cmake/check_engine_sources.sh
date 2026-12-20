#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The engine uses Qt Core, Gui and Network only (docs/ARCHITECTURE.md §1).
# engine/CMakeLists.txt checks what the engine links; this checks what its
# sources include and declare, so a QML registration or a Qt Quick header
# fails CI even before anything links it. Run from anywhere.

root=$(cd "$(dirname "$0")/.." && pwd)
pattern='#[[:space:]]*include[[:space:]]*[<"](Qt(Qml|Quick|QuickControls2|Widgets)/|QQml|QQuick|QJS|QApplication|QWidget|QtQml|QtQuick|QtWidgets)|QML_(ELEMENT|NAMED_ELEMENT|SINGLETON|UNCREATABLE)|qmlRegister|QApplication'

if grep -rnE "$pattern" "$root/engine"; then
    echo "engine/ must not use Qt Quick, QML or Widgets (docs/ARCHITECTURE.md §1)" >&2
    exit 1
fi
echo "engine/: no Qt Quick, QML or Widgets"
