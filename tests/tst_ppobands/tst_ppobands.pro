include(../common/common.pri)
TARGET = tst_ppobands
# Abstract::Source uses QColor and is registered with QML.
QT += gui qml
INCLUDEPATH += $$OSM_SRC/chart $$OSM_SRC/common
SOURCES += tst_ppobands.cpp \
    $$OSM_SRC/chart/frequencybasedserieshelper.cpp \
    $$OSM_SRC/abstract/source.cpp \
    $$OSM_SRC/abstract/data.cpp \
    $$OSM_SRC/abstract/levelsdata.cpp \
    $$OSM_SRC/shared/source_shared.cpp \
    $$OSM_SRC/math/meter.cpp \
    $$OSM_SRC/math/weighting.cpp \
    $$OSM_SRC/math/biquad.cpp \
    $$OSM_SRC/math/complex.cpp
HEADERS += $$OSM_SRC/abstract/source.h
