include(../common/common.pri)
TARGET = tst_averaging
SOURCES += tst_averaging.cpp \
    $$OSM_ENGINE/math/averaging.cpp \
    $$OSM_ENGINE/math/complex.cpp
