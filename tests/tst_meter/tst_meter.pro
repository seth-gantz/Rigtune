include(../common/common.pri)
TARGET = tst_meter
SOURCES += tst_meter.cpp \
    $$OSM_ENGINE/math/meter.cpp \
    $$OSM_ENGINE/math/leq.cpp \
    $$OSM_ENGINE/math/integration_tree.cpp \
    $$OSM_ENGINE/math/weighting.cpp \
    $$OSM_ENGINE/math/biquad.cpp
