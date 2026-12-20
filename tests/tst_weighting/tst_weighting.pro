include(../common/common.pri)
TARGET = tst_weighting
SOURCES += tst_weighting.cpp \
    $$OSM_ENGINE/math/weighting.cpp \
    $$OSM_ENGINE/math/biquad.cpp
