# SPDX-License-Identifier: GPL-3.0-or-later
#
# Qt 5 build of the offline runner: the reference side of the Phase 1
# parity check (docs/PLAN.md §1.2), built from the unported sources.
#
#   git worktree add --detach /tmp/qt5ref tests-ci
#   mkdir build-runner-qt5 && cd build-runner-qt5
#   /usr/lib/qt5/bin/qmake OSM_ROOT=/tmp/qt5ref \
#       ../tools/offline-runner/qt5/offline-runner.pro && make -j4
#
# OSM_ROOT is the checkout whose engine is built; it defaults to this one.
# Both layouts work: tests-ci's, with everything under src/, and v2's, with
# the engine under engine/ (so a v2 commit can also be built with Qt 5 to
# narrow down a difference). The runner's own files always come from this
# checkout.
#
# Compiler settings follow OpenSoundMeter.pro's Linux release build: qmake's
# default -O2, C++17 with GNU extensions (c++1z), no -ffast-math, the app's
# defines. audio/client.cpp and the platform plugins are replaced by
# ../fakeclient.cpp.

TEMPLATE = app
TARGET = offline-runner
# widgets: common/workingfolder.cpp (linked through Settings, never called
# here because Measurement has no Settings object) includes QApplication.
QT += core gui qml widgets
CONFIG += c++1z console release
CONFIG -= app_bundle debug

isEmpty(OSM_ROOT): OSM_ROOT = $$clean_path($$PWD/../../..)
RUNNER = $$clean_path($$PWD/..)

exists($$OSM_ROOT/engine/source/measurement.cpp) {
    OSM_ENGINE = $$OSM_ROOT/engine
} else: exists($$OSM_ROOT/src/source/measurement.cpp) {
    OSM_ENGINE = $$OSM_ROOT/src
} else {
    error("OSM_ROOT=$$OSM_ROOT holds no engine sources")
}
OSM_SRC = $$OSM_ROOT/src

# Before the engine Context (ARCHITECTURE T23, T24) the audio client and the
# generator thread are singletons; the runner and its fake client follow.
!exists($$OSM_ENGINE/context/context.h): DEFINES += OFFLINE_RUNNER_SINGLETONS

for (dir, $$list(meta common remote generator source)) {
    INCLUDEPATH += $$OSM_ENGINE/$$dir
}
INCLUDEPATH += $$OSM_ENGINE $$OSM_SRC $$OSM_SRC/chart $$OSM_SRC/common $$OSM_SRC/model $$RUNNER

DEFINES += QT_DEPRECATED_WARNINGS QT_MESSAGELOGCONTEXT APP_GIT_VERSION=\\\"offline-runner\\\"
unix:!macx: QMAKE_CXXFLAGS_RELEASE += -fno-fast-math

equals(QT_ARCH, "arm64")|equals(QT_ARCH, "arm") {
    OSM_SIMD_SOURCES =
} else {
    OSM_SIMD_SOURCES = $$OSM_ENGINE/math/ssemath.cpp
}

SOURCES += \
    $$RUNNER/main.cpp \
    $$RUNNER/fakeclient.cpp \
    $$RUNNER/wavreader.cpp

HEADERS += \
    $$RUNNER/fakeclient.h \
    $$RUNNER/wavreader.h

# Engine units, by their path under the engine directory.
OSM_UNITS = \
    source/measurement source/stored \
    abstract/source abstract/data abstract/levelsdata \
    shared/source_shared \
    meta/metabase meta/metameasurement meta/metastored \
    audio/deviceinfo audio/format audio/plugin audio/stream \
    common/notifier common/wavfile \
    generator/generatorthread generator/outputdevice generator/whitenoise \
    generator/pinknoise generator/sinnoise generator/sinsweep generator/musicnoise \
    generator/burstnoise generator/mlsplus generator/brownnoise generator/sinburst \
    math/averaging math/bandpass math/biquad math/coherence math/complex \
    math/deconvolution math/fouriertransform math/lowpassfilter math/meter \
    math/notch math/weighting math/windowfunction math/leq math/integration_tree \
    math/equalloudnesscontour

# SourceList's item types, for the .osm fixtures (--fixtures, docs/PLAN.md
# §1.2 step 5).
OSM_UNITS += \
    source/union source/sourcewindowing source/standardline source/filtersource \
    source/group source/equalizer \
    meta/metafilter meta/metawindowing meta/metaequalizer \
    remote/item remote/items/groupitem

for (unit, OSM_UNITS) {
    SOURCES += $$OSM_ENGINE/$${unit}.cpp
    exists($$OSM_ENGINE/$${unit}.h): HEADERS += $$OSM_ENGINE/$${unit}.h
}

# InputDevice sits at the top of src/ on tests-ci and in source/ on v2.
exists($$OSM_ENGINE/source/inputdevice.cpp) {
    SOURCES += $$OSM_ENGINE/source/inputdevice.cpp
    HEADERS += $$OSM_ENGINE/source/inputdevice.h
} else {
    SOURCES += $$OSM_ENGINE/inputdevice.cpp
    HEADERS += $$OSM_ENGINE/inputdevice.h
}

# So does SourceList.
exists($$OSM_ENGINE/source/sourcelist.cpp) {
    SOURCES += $$OSM_ENGINE/source/sourcelist.cpp
    HEADERS += $$OSM_ENGINE/source/sourcelist.h
} else {
    SOURCES += $$OSM_ENGINE/sourcelist.cpp
    HEADERS += $$OSM_ENGINE/sourcelist.h
}

# Settings stays outside the engine; Measurement links to it until its dead
# Settings code is removed (T6).
exists($$OSM_SRC/common/settings.cpp) {
    SOURCES += $$OSM_SRC/common/settings.cpp $$OSM_SRC/common/workingfolder.cpp
    HEADERS += $$OSM_SRC/common/settings.h
}

# client.h declares the Client QObject; moc it, but link the fake.
HEADERS += \
    $$OSM_ENGINE/audio/client.h \
    $$OSM_ENGINE/math/bessellpf.h

SOURCES += $$OSM_SIMD_SOURCES
