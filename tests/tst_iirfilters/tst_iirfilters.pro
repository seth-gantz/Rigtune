include(../common/common.pri)
TARGET = tst_iirfilters
SOURCES += tst_iirfilters.cpp \
    $$OSM_ENGINE/math/biquad.cpp \
    $$OSM_ENGINE/math/bandpass.cpp \
    $$OSM_ENGINE/math/lowpassfilter.cpp \
    $$OSM_ENGINE/math/notch.cpp
