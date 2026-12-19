# Everything GeneratorThread needs to link: all generators, the audio client
# with the platform's output plugin (same selection as OpenSoundMeter.pro),
# and the notifier. Used by tst_generators (SinSweep needs a GeneratorThread
# parent) and tst_threads. No audio device is required: without one the
# client simply lists no devices.
#
# The Music-Noise samples (audio/noises.qrc, 15 MB) are only compiled in with
# CONFIG += osm_music_noise; without them MusicNoise logs "can't load
# Music-Noise" once and outputs NaN, which no test uses.

INCLUDEPATH += $$OSM_SRC/common $$OSM_SRC/generator

OSM_GENERATOR_NAMES = generatorthread outputdevice whitenoise pinknoise sinnoise \
    sinsweep musicnoise burstnoise mlsplus brownnoise sinburst
for (name, OSM_GENERATOR_NAMES) {
    SOURCES += $$OSM_SRC/generator/$${name}.cpp
    HEADERS += $$OSM_SRC/generator/$${name}.h
}

SOURCES += \
    $$OSM_SRC/common/notifier.cpp \
    $$OSM_SRC/common/wavfile.cpp \
    $$OSM_SRC/audio/client.cpp \
    $$OSM_SRC/audio/deviceinfo.cpp \
    $$OSM_SRC/audio/format.cpp \
    $$OSM_SRC/audio/plugin.cpp \
    $$OSM_SRC/audio/stream.cpp
HEADERS += \
    $$OSM_SRC/common/notifier.h \
    $$OSM_SRC/common/wavfile.h \
    $$OSM_SRC/audio/client.h \
    $$OSM_SRC/audio/deviceinfo.h \
    $$OSM_SRC/audio/format.h \
    $$OSM_SRC/audio/plugin.h \
    $$OSM_SRC/audio/stream.h

macx {
    HEADERS += $$OSM_SRC/audio/plugins/coreaudio.h
    SOURCES += $$OSM_SRC/audio/plugins/coreaudio.cpp
    LIBS += -framework CoreAudio -framework AudioToolbox
}
win32 {
    HEADERS += $$OSM_SRC/audio/plugins/wasapi.h
    SOURCES += $$OSM_SRC/audio/plugins/wasapi.cpp
    LIBS += ole32.lib
}
unix:!macx:!ios {
    HEADERS += $$OSM_SRC/audio/plugins/alsa.h
    SOURCES += $$OSM_SRC/audio/plugins/alsa.cpp
    LIBS += -lasound
}

osm_music_noise: RESOURCES += $$OSM_ROOT/audio/noises.qrc
