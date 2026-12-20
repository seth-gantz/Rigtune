include(../common/common.pri)
TARGET = tst_ppobands
# Abstract::Source uses QColor and is registered with QML.
QT += gui qml
INCLUDEPATH += $$OSM_SRC/chart $$OSM_ENGINE/common
SOURCES += tst_ppobands.cpp \
    $$OSM_SRC/chart/frequencybasedserieshelper.cpp \
    $$OSM_ENGINE/abstract/source.cpp \
    $$OSM_ENGINE/abstract/data.cpp \
    $$OSM_ENGINE/abstract/levelsdata.cpp \
    $$OSM_ENGINE/shared/source_shared.cpp \
    $$OSM_ENGINE/math/meter.cpp \
    $$OSM_ENGINE/math/weighting.cpp \
    $$OSM_ENGINE/math/biquad.cpp \
    $$OSM_ENGINE/math/complex.cpp
HEADERS += $$OSM_ENGINE/abstract/source.h
