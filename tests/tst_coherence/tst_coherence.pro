include(../common/common.pri)
TARGET = tst_coherence
# coherence.h includes abstract/source.h, which needs QtGui headers (QColor).
QT += gui
SOURCES += tst_coherence.cpp \
    $$OSM_SRC/math/coherence.cpp \
    $$OSM_FFT_SOURCES
HEADERS += $$OSM_FFT_HEADERS
