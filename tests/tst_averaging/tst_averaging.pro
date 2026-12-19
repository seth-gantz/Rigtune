include(../common/common.pri)
TARGET = tst_averaging
SOURCES += tst_averaging.cpp \
    $$OSM_SRC/math/averaging.cpp \
    $$OSM_SRC/math/complex.cpp
