include(../common/common.pri)
TARGET = tst_weighting
SOURCES += tst_weighting.cpp \
    $$OSM_SRC/math/weighting.cpp \
    $$OSM_SRC/math/biquad.cpp
