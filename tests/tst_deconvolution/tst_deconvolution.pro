include(../common/common.pri)
TARGET = tst_deconvolution
SOURCES += tst_deconvolution.cpp \
    $$OSM_ENGINE/math/deconvolution.cpp \
    $$OSM_FFT_SOURCES
HEADERS += $$OSM_FFT_HEADERS
