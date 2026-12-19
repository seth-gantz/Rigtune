include(../common/common.pri)
TARGET = tst_meter
SOURCES += tst_meter.cpp \
    $$OSM_SRC/math/meter.cpp \
    $$OSM_SRC/math/leq.cpp \
    $$OSM_SRC/math/integration_tree.cpp \
    $$OSM_SRC/math/weighting.cpp \
    $$OSM_SRC/math/biquad.cpp
