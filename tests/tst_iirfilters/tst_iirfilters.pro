include(../common/common.pri)
TARGET = tst_iirfilters
SOURCES += tst_iirfilters.cpp \
    $$OSM_SRC/math/biquad.cpp \
    $$OSM_SRC/math/bandpass.cpp \
    $$OSM_SRC/math/lowpassfilter.cpp \
    $$OSM_SRC/math/notch.cpp
