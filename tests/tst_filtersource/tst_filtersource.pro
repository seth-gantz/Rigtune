include(../common/common.pri)
TARGET = tst_filtersource
# FilterSource is a QML-registered QObject (QML_ELEMENT, QColor in Source).
QT += gui qml
INCLUDEPATH += $$OSM_ENGINE/meta $$OSM_ENGINE/common $$OSM_ENGINE/source

SOURCES += tst_filtersource.cpp \
    $$OSM_ENGINE/source/filtersource.cpp \
    $$OSM_ENGINE/source/stored.cpp \
    $$OSM_ENGINE/abstract/source.cpp \
    $$OSM_ENGINE/abstract/data.cpp \
    $$OSM_ENGINE/abstract/levelsdata.cpp \
    $$OSM_ENGINE/shared/source_shared.cpp \
    $$OSM_ENGINE/meta/metabase.cpp \
    $$OSM_ENGINE/meta/metafilter.cpp \
    $$OSM_ENGINE/meta/metameasurement.cpp \
    $$OSM_ENGINE/meta/metastored.cpp \
    $$OSM_ENGINE/common/wavfile.cpp \
    $$OSM_ENGINE/math/meter.cpp \
    $$OSM_ENGINE/math/weighting.cpp \
    $$OSM_ENGINE/math/biquad.cpp \
    $$OSM_FFT_SOURCES
HEADERS += \
    $$OSM_ENGINE/source/filtersource.h \
    $$OSM_ENGINE/source/stored.h \
    $$OSM_ENGINE/abstract/source.h \
    $$OSM_ENGINE/meta/metabase.h \
    $$OSM_ENGINE/meta/metafilter.h \
    $$OSM_ENGINE/meta/metameasurement.h \
    $$OSM_ENGINE/meta/metastored.h \
    $$OSM_ENGINE/math/bessellpf.h \
    $$OSM_FFT_HEADERS
