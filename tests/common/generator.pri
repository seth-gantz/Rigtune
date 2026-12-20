# Everything GeneratorThread needs to link: all generators, the audio client
# with the platform's output plugin (same selection as OpenSoundMeter.pro),
# and the notifier. Used by tst_generators (SinSweep needs a GeneratorThread
# parent) and tst_threads. No audio device is required: without one the
# client simply lists no devices.
#
# The Music-Noise samples (audio/noises.qrc, 15 MB) are only compiled in with
# CONFIG += osm_music_noise; without them MusicNoise logs "can't load
# Music-Noise" once and outputs NaN, which no test uses.

INCLUDEPATH += $$OSM_ENGINE/common $$OSM_ENGINE/generator

OSM_GENERATOR_NAMES = generatorthread outputdevice whitenoise pinknoise sinnoise \
    sinsweep musicnoise burstnoise mlsplus brownnoise sinburst
for (name, OSM_GENERATOR_NAMES) {
    SOURCES += $$OSM_ENGINE/generator/$${name}.cpp
    HEADERS += $$OSM_ENGINE/generator/$${name}.h
}

SOURCES += \
    $$OSM_ENGINE/common/notifier.cpp \
    $$OSM_ENGINE/common/wavfile.cpp \
    $$OSM_ENGINE/audio/client.cpp \
    $$OSM_ENGINE/audio/deviceinfo.cpp \
    $$OSM_ENGINE/audio/format.cpp \
    $$OSM_ENGINE/audio/plugin.cpp \
    $$OSM_ENGINE/audio/stream.cpp
HEADERS += \
    $$OSM_ENGINE/common/notifier.h \
    $$OSM_ENGINE/common/wavfile.h \
    $$OSM_ENGINE/audio/client.h \
    $$OSM_ENGINE/audio/deviceinfo.h \
    $$OSM_ENGINE/audio/format.h \
    $$OSM_ENGINE/audio/plugin.h \
    $$OSM_ENGINE/audio/stream.h

macx {
    HEADERS += $$OSM_ENGINE/audio/plugins/coreaudio.h
    SOURCES += $$OSM_ENGINE/audio/plugins/coreaudio.cpp
    LIBS += -framework CoreAudio -framework AudioToolbox
}
win32 {
    HEADERS += $$OSM_ENGINE/audio/plugins/wasapi.h
    SOURCES += $$OSM_ENGINE/audio/plugins/wasapi.cpp
    LIBS += ole32.lib
}
unix:!macx:!ios {
    HEADERS += $$OSM_ENGINE/audio/plugins/alsa.h
    SOURCES += $$OSM_ENGINE/audio/plugins/alsa.cpp
    LIBS += -lasound
}

osm_music_noise: RESOURCES += $$OSM_ROOT/audio/noises.qrc
