# SPDX-License-Identifier: GPL-3.0-or-later
#
# Qt 5 build of the offline runner, against the unported sources: the
# reference side of the Phase 1 parity check (docs/PLAN.md §1.2).
#
#   git worktree add --detach /tmp/qt5ref tests-ci
#   mkdir build-runner-qt5 && cd build-runner-qt5
#   /usr/lib/qt5/bin/qmake OSM_SRC=/tmp/qt5ref/src \
#       ../tools/offline-runner/qt5/offline-runner.pro && make -j4
#
# OSM_SRC defaults to src/ of this checkout, which is the same tree as
# tests-ci until Phase 1 moves it. The runner's own files always come from
# this checkout.
#
# Compiler settings follow OpenSoundMeter.pro's Linux release build: qmake's
# default -O2, C++17 with GNU extensions (c++1z), no -ffast-math, the app's
# defines. src/audio/client.cpp and the platform plugins are replaced by
# ../fakeclient.cpp.

TEMPLATE = app
TARGET = offline-runner
# widgets: common/workingfolder.cpp (linked through Settings, never called
# here because Measurement has no Settings object) includes QApplication.
QT += core gui qml widgets
CONFIG += c++1z console release
CONFIG -= app_bundle debug

isEmpty(OSM_SRC): OSM_SRC = $$clean_path($$PWD/../../../src)
RUNNER = $$clean_path($$PWD/..)

!exists($$OSM_SRC/source/measurement.cpp): error("OSM_SRC=$$OSM_SRC does not hold the engine sources")

INCLUDEPATH += \
    $$OSM_SRC \
    $$OSM_SRC/meta \
    $$OSM_SRC/chart \
    $$OSM_SRC/common \
    $$OSM_SRC/remote \
    $$OSM_SRC/generator \
    $$OSM_SRC/source \
    $$OSM_SRC/model \
    $$RUNNER

DEFINES += QT_DEPRECATED_WARNINGS QT_MESSAGELOGCONTEXT APP_GIT_VERSION=\\\"offline-runner\\\"
unix:!macx: QMAKE_CXXFLAGS_RELEASE += -fno-fast-math

equals(QT_ARCH, "arm64")|equals(QT_ARCH, "arm") {
    OSM_SIMD_SOURCES =
} else {
    OSM_SIMD_SOURCES = $$OSM_SRC/math/ssemath.cpp
}

SOURCES += \
    $$RUNNER/main.cpp \
    $$RUNNER/fakeclient.cpp \
    $$RUNNER/wavreader.cpp

HEADERS += \
    $$RUNNER/fakeclient.h \
    $$RUNNER/wavreader.h

OSM_UNITS = \
    source/measurement source/stored \
    abstract/source abstract/data abstract/levelsdata \
    shared/source_shared \
    meta/metabase meta/metameasurement meta/metastored \
    inputdevice \
    audio/deviceinfo audio/format audio/plugin audio/stream \
    common/notifier common/wavfile common/settings common/workingfolder \
    generator/generatorthread generator/outputdevice generator/whitenoise \
    generator/pinknoise generator/sinnoise generator/sinsweep generator/musicnoise \
    generator/burstnoise generator/mlsplus generator/brownnoise generator/sinburst \
    math/averaging math/bandpass math/biquad math/coherence math/complex \
    math/deconvolution math/fouriertransform math/lowpassfilter math/meter \
    math/notch math/weighting math/windowfunction math/leq math/integration_tree \
    math/equalloudnesscontour

for (unit, OSM_UNITS) {
    SOURCES += $$OSM_SRC/$${unit}.cpp
    exists($$OSM_SRC/$${unit}.h): HEADERS += $$OSM_SRC/$${unit}.h
}

# client.h declares the Client QObject; moc it, but link the fake.
HEADERS += \
    $$OSM_SRC/audio/client.h \
    $$OSM_SRC/math/bessellpf.h

SOURCES += $$OSM_SIMD_SOURCES
