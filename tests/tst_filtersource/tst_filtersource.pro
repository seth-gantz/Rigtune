include(../common/common.pri)
TARGET = tst_filtersource
# FilterSource is a QML-registered QObject (QML_ELEMENT, QColor in Source).
QT += gui qml
INCLUDEPATH += $$OSM_SRC/meta $$OSM_SRC/common $$OSM_SRC/source

SOURCES += tst_filtersource.cpp \
    $$OSM_SRC/source/filtersource.cpp \
    $$OSM_SRC/source/stored.cpp \
    $$OSM_SRC/abstract/source.cpp \
    $$OSM_SRC/abstract/data.cpp \
    $$OSM_SRC/abstract/levelsdata.cpp \
    $$OSM_SRC/shared/source_shared.cpp \
    $$OSM_SRC/meta/metabase.cpp \
    $$OSM_SRC/meta/metafilter.cpp \
    $$OSM_SRC/meta/metameasurement.cpp \
    $$OSM_SRC/meta/metastored.cpp \
    $$OSM_SRC/common/wavfile.cpp \
    $$OSM_SRC/math/meter.cpp \
    $$OSM_SRC/math/weighting.cpp \
    $$OSM_SRC/math/biquad.cpp \
    $$OSM_FFT_SOURCES
HEADERS += \
    $$OSM_SRC/source/filtersource.h \
    $$OSM_SRC/source/stored.h \
    $$OSM_SRC/abstract/source.h \
    $$OSM_SRC/meta/metabase.h \
    $$OSM_SRC/meta/metafilter.h \
    $$OSM_SRC/meta/metameasurement.h \
    $$OSM_SRC/meta/metastored.h \
    $$OSM_SRC/math/bessellpf.h \
    $$OSM_FFT_HEADERS
