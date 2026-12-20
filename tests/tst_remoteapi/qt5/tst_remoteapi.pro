# SPDX-License-Identifier: GPL-3.0-or-later
#
# Qt 5 build of tst_remoteapi against unported sources, to check that the
# Qt 6 port publishes the same remote protocol (ARCHITECTURE T15):
#
#   git worktree add --detach /tmp/qt5ref tests-ci
#   mkdir build-remoteapi-qt5 && cd build-remoteapi-qt5
#   /usr/lib/qt5/bin/qmake OSM_ROOT=/tmp/qt5ref \
#       ../tests/tst_remoteapi/qt5/tst_remoteapi.pro && make -j4
#   ./tst_remoteapi
#
# It compares with this checkout's tests/tst_remoteapi/remoteapi.txt. The
# engine is never run: the test reads only static meta-objects, so the
# audio client is the offline runner's stand-in.

TEMPLATE = app
TARGET = tst_remoteapi
QT += core gui network qml widgets testlib
CONFIG += c++1z console release testcase
CONFIG -= app_bundle debug

isEmpty(OSM_ROOT): error("Set OSM_ROOT to a tests-ci checkout")
HERE = $$clean_path($$PWD/..)
RUNNER = $$clean_path($$PWD/../../../tools/offline-runner)
OSM_ENGINE = $$OSM_ROOT/src
!exists($$OSM_ENGINE/remote/server.cpp): error("OSM_ROOT=$$OSM_ROOT is not a tests-ci checkout")

for (dir, $$list(meta common remote generator source chart model)) {
    INCLUDEPATH += $$OSM_ENGINE/$$dir
}
INCLUDEPATH += $$OSM_ENGINE $$RUNNER

DEFINES += QT_DEPRECATED_WARNINGS QT_MESSAGELOGCONTEXT APP_GIT_VERSION=\\\"qt5\\\"
DEFINES += REMOTEAPI_SNAPSHOT=\\\"$$HERE/remoteapi.txt\\\"

SOURCES += $$HERE/tst_remoteapi.cpp $$RUNNER/fakeclient.cpp
HEADERS += $$RUNNER/fakeclient.h

OSM_UNITS = \
    source/measurement source/stored source/union source/standardline \
    source/group source/equalizer source/filtersource source/sourcewindowing \
    sourcelist inputdevice \
    abstract/source abstract/data abstract/levelsdata \
    shared/source_shared shared/sourcelist_shared \
    meta/metabase meta/metameasurement meta/metastored meta/metagroup \
    meta/metaequalizer meta/metafilter meta/metawindowing meta/metastandardline \
    meta/metaunion \
    remote/item remote/generatorremote remote/items/groupitem \
    remote/items/measurementitem remote/items/storeditem \
    audio/deviceinfo audio/format audio/plugin audio/stream \
    common/notifier common/wavfile common/settings common/workingfolder \
    generator/generator generator/generatorthread generator/outputdevice \
    generator/whitenoise generator/pinknoise generator/sinnoise generator/sinsweep \
    generator/musicnoise generator/burstnoise generator/mlsplus generator/brownnoise \
    generator/sinburst generator/mnoise generator/wav \
    math/averaging math/bandpass math/biquad math/coherence math/complex \
    math/deconvolution math/fouriertransform math/lowpassfilter math/meter \
    math/notch math/weighting math/windowfunction math/leq math/integration_tree \
    math/equalloudnesscontour math/ssemath math/bessellpf math/filter \
    math/butterworth math/linkwitzriley math/allpass

for (unit, OSM_UNITS) {
    exists($$OSM_ENGINE/$${unit}.cpp): SOURCES += $$OSM_ENGINE/$${unit}.cpp
    exists($$OSM_ENGINE/$${unit}.h): HEADERS += $$OSM_ENGINE/$${unit}.h
}

# client.h declares the Client QObject; moc it, but link the stand-in.
HEADERS += $$OSM_ENGINE/audio/client.h
