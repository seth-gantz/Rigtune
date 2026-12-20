# Settings shared by every test project. Mirrors the parts of
# OpenSoundMeter.pro that affect how the math compiles (language level,
# defines, SIMD selection), so tests exercise the same code paths as the app.

QT += testlib
QT -= gui
CONFIG += c++1z console testcase
CONFIG -= app_bundle

OSM_ROOT   = $$clean_path($$PWD/../..)
OSM_ENGINE = $$OSM_ROOT/engine
OSM_SRC    = $$OSM_ROOT/src

INCLUDEPATH += $$OSM_ENGINE $$OSM_SRC $$OSM_SRC/model $$PWD

# Same defines as the application build.
DEFINES += QT_DEPRECATED_WARNINGS QT_MESSAGELOGCONTEXT

# Reference data directory, absolute, forward slashes on every platform.
DEFINES += OSM_TEST_REFERENCE_DIR=\\\"$$clean_path($$PWD/../reference)\\\"

# SIMD: the app uses ssemath on x86-64 and armmath.h (NEON) on ARM.
equals(QT_ARCH, "arm64")|equals(QT_ARCH, "arm") {
    OSM_SIMD_SOURCES =
} else {
    OSM_SIMD_SOURCES = $$OSM_ENGINE/math/ssemath.cpp
}

# Sanitizers. Qt's sanitizer.prf adds -fsanitize=...; make UBSan fatal so a
# report fails the test instead of only printing a message.
#
# Qt's mkspec also adds -fsanitize=float-divide-by-zero. That check is not part
# of -fsanitize=undefined on purpose: float division by zero is defined by
# IEEE 754 (C++ Annex F / is_iec559) and gives +-inf or NaN. The code relies
# on it in places, e.g. Complex::normalize() of a zero value (NaN phase),
# WindowFunction::setType() before setSize() (0/0 overwritten by setSize) and
# the ppo = 0 path of FrequencyBasedSeriesHelper (1/0 = inf factor). Those
# sites are listed in tests/README.md; the job looks for real UB.
QMAKE_SANITIZE_UNDEFINED_CFLAGS   -= -fsanitize=float-divide-by-zero
QMAKE_SANITIZE_UNDEFINED_CXXFLAGS -= -fsanitize=float-divide-by-zero
QMAKE_SANITIZE_UNDEFINED_LFLAGS   -= -fsanitize=float-divide-by-zero
sanitize_undefined {
    QMAKE_CXXFLAGS += -fno-sanitize-recover=undefined
    QMAKE_LFLAGS   += -fno-sanitize-recover=undefined
}
sanitize_address|sanitize_undefined|sanitize_thread {
    QMAKE_CXXFLAGS += -fno-omit-frame-pointer -g
}

# Release-mode flags match the app (it disables fast-math on Linux).
unix:!macx: QMAKE_CXXFLAGS_RELEASE += -fno-fast-math

# MSVC: M_PI and friends need _USE_MATH_DEFINES before <cmath>; read sources
# as UTF-8 (comments use symbols such as − and ±), whatever the
# machine's code page.
win32: DEFINES += _USE_MATH_DEFINES
msvc: QMAKE_CXXFLAGS += /utf-8

# Source groups that several tests need.
OSM_FFT_SOURCES = \
    $$OSM_ENGINE/math/fouriertransform.cpp \
    $$OSM_ENGINE/math/windowfunction.cpp \
    $$OSM_ENGINE/math/complex.cpp \
    $$OSM_SIMD_SOURCES
OSM_FFT_HEADERS = \
    $$OSM_ENGINE/math/windowfunction.h

HEADERS += $$PWD/testutil.h $$PWD/threadutil.h
