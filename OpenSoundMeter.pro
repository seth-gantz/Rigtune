TEMPLATE = app

QT += qml quick quickcontrols2 core
CONFIG += c++1z
CONFIG += sdk_no_version_check
CONFIG += qmltypes
QML_IMPORT_NAME = OpenSoundMeterModule
QML_IMPORT_MAJOR_VERSION = 1

SOURCES += src/main.cpp \
    engine/abstract/data.cpp \
    engine/abstract/levelsdata.cpp \
    engine/abstract/source.cpp \
    engine/audio/client.cpp \
    engine/audio/deviceinfo.cpp \
    src/audio/devicemodel.cpp \
    engine/audio/format.cpp \
    engine/audio/plugin.cpp \
    engine/audio/stream.cpp \
    \
    src/chart/crestfactorplot.cpp \
    src/chart/cursorhelper.cpp \
    src/chart/frequencybasedplot.cpp \
    src/chart/frequencybasedserieshelper.cpp \
    src/chart/groupdelayplot.cpp \
    src/chart/levelobject.cpp \
    src/chart/levelplot.cpp \
    src/chart/meterplot.cpp \
    src/chart/nyquistplot.cpp \
    src/chart/palette.cpp \
    src/chart/phasedelayplot.cpp \
    src/chart/seriesesitem.cpp \
    src/chart/spectrogramplot.cpp \
    src/chart/stepplot.cpp \
    src/chart/coherenceplot.cpp \
    src/chart/axis.cpp \
    src/chart/painteditem.cpp \
    src/chart/variablechart.cpp \
    src/chart/plot.cpp \
    src/chart/rtaplot.cpp \
    src/chart/impulseplot.cpp \
    src/chart/phaseplot.cpp \
    src/chart/magnitudeplot.cpp \
    src/chart/xyplot.cpp \
    \
    src/common/autosaver.cpp \
    src/common/recentfilesmodel.cpp \
    engine/common/wavfile.cpp \
    src/common/workingfolder.cpp \
    src/common/appearance.cpp \
    engine/common/logger.cpp \
    engine/common/notifier.cpp \
    engine/common/profiler.cpp \
    src/common/settings.cpp \
    \
    src/filesystem/dialog.cpp \
    src/filesystem/dialogPlugin.cpp \
    src/filesystem/plugins/widgetdialogplugin.cpp \
    \
    engine/generator/generator.cpp \
    engine/generator/generatorthread.cpp \
    engine/generator/pinknoise.cpp \
    engine/generator/outputdevice.cpp \
    engine/generator/whitenoise.cpp \
    engine/generator/sinnoise.cpp \
    engine/generator/sinsweep.cpp \
    engine/generator/brownnoise.cpp \
    engine/generator/burstnoise.cpp \
    src/generator/channelmodel.cpp \
    engine/generator/mlsplus.cpp \
    engine/generator/musicnoise.cpp \
    engine/generator/sinburst.cpp \
    engine/generator/wav.cpp \
    engine/generator/mnoise.cpp \
    \
    engine/source/inputdevice.cpp \
    engine/meta/metaequalizer.cpp \
    engine/shared/sourcelist_shared.cpp \
    engine/source/equalizer.cpp \
    engine/source/sourcelist.cpp \
    engine/source/targettrace.cpp \
    \
    engine/math/bandpass.cpp \
    engine/math/biquad.cpp \
    engine/math/equalloudnesscontour.cpp \
    engine/math/integration_tree.cpp \
    engine/math/leq.cpp \
    engine/math/lowpassfilter.cpp \
    engine/math/notch.cpp \
    engine/math/weighting.cpp \
    engine/math/meter.cpp \
    engine/math/coherence.cpp \
    engine/math/averaging.cpp \
    engine/math/complex.cpp \
    engine/math/fouriertransform.cpp \
    engine/math/windowfunction.cpp \
    engine/math/deconvolution.cpp \
    \
    engine/meta/metabase.cpp \
    engine/meta/metafilter.cpp \
    engine/meta/metameasurement.cpp \
    engine/meta/metastored.cpp \
    engine/meta/metawindowing.cpp \
    \
    src/model/metertablemodel.cpp \
    src/model/sourcemodel.cpp \
    \
    engine/remote/generatorremote.cpp \
    engine/remote/item.cpp \
    engine/remote/items/groupitem.cpp \
    engine/remote/items/measurementitem.cpp \
    engine/remote/items/storeditem.cpp \
    engine/remote/network.cpp \
    engine/remote/remoteclient.cpp \
    engine/remote/server.cpp \
    engine/remote/tcpreciever.cpp \
    \
    engine/shared/source_shared.cpp \
    engine/source/filtersource.cpp \
    engine/source/group.cpp \
    engine/source/sourcewindowing.cpp \
    engine/source/standardline.cpp \
    engine/source/union.cpp \
    engine/source/stored.cpp \
    engine/source/measurement.cpp \
    \

RESOURCES += qml.qrc \
    audio/noises.qrc \
    fonts/fonts.qrc \
    images.qrc \
    shaders/shaders.qrc

# Additional import path used to resolve QML modules in Qt Creator's code model
QML_IMPORT_PATH = qml

# Additional import path used to resolve QML modules just for Qt Quick Designer
QML_DESIGNER_IMPORT_PATH =

# The following define makes your compiler emit warnings if you use
# any feature of Qt which as been marked deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if you use deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

INCLUDEPATH += \
    src \
    src/chart \
    src/common \
    src/generator \
    src/model \
    engine \
    engine/meta \
    engine/common \
    engine/remote \
    engine/generator \
    engine/source \
    engine/audio

HEADERS += \
    engine/abstract/data.h \
    engine/abstract/levelsdata.h \
    engine/abstract/source.h \
    engine/audio/client.h \
    engine/audio/deviceinfo.h \
    src/audio/devicemodel.h \
    engine/audio/format.h \
    engine/audio/plugin.h \
    engine/audio/stream.h \
    src/chart/crestfactorplot.h \
    src/chart/cursorhelper.h \
    src/chart/frequencybasedplot.h \
    src/chart/frequencybasedserieshelper.h \
    src/chart/groupdelayplot.h \
    src/chart/levelobject.h \
    src/chart/levelplot.h \
    src/chart/meterplot.h \
    src/chart/nyquistplot.h \
    src/chart/palette.h \
    src/chart/phasedelayplot.h \
    src/chart/plotpadding.h \
    src/chart/seriesesitem.h \
    src/chart/seriesitem.h \
    src/chart/spectrogramplot.h \
    src/chart/stepplot.h \
    src/chart/coherenceplot.h \
    engine/common/atomic.h \
    src/common/autosaver.h \
    src/common/recentfilesmodel.h \
    engine/common/wavfile.h \
    src/common/workingfolder.h \
    src/filesystem/dialog.h \
    src/filesystem/dialogPlugin.h \
    src/filesystem/plugins/widgetdialogplugin.h \
    engine/meta/metaequalizer.h \
    engine/shared/sourcelist_shared.h \
    engine/source/equalizer.h \
    engine/source/filtersource.h \
    engine/generator/brownnoise.h \
    engine/generator/burstnoise.h \
    src/generator/channelmodel.h \
    engine/generator/mlsplus.h \
    engine/generator/musicnoise.h \
    engine/generator/sinburst.h \
    engine/generator/wav.h \
    engine/source/inputdevice.h \
    src/common/appearance.h \
    engine/common/logger.h \
    engine/generator/mnoise.h \
    engine/common/notifier.h \
    engine/common/profiler.h \
    engine/math/bandpass.h \
    engine/math/bessellpf.h \
    engine/math/biquad.h \
    engine/math/equalloudnesscontour.h \
    engine/math/filter.h \
    engine/math/integration_tree.h \
    engine/math/leq.h \
    engine/math/lowpassfilter.h \
    engine/math/notch.h \
    engine/math/weighting.h \
    engine/meta/metabase.h \
    engine/meta/metafilter.h \
    engine/meta/metagroup.h \
    engine/meta/metameasurement.h \
    engine/meta/metastored.h \
    engine/meta/metawindowing.h \
    engine/remote/generatorremote.h \
    engine/remote/item.h \
    engine/remote/items/groupitem.h \
    engine/remote/items/measurementitem.h \
    engine/remote/items/storeditem.h \
    engine/remote/network.h \
    engine/remote/remoteclient.h \
    engine/remote/server.h \
    engine/remote/tcpreciever.h \
    engine/source/group.h \
    engine/source/sourcewindowing.h \
    engine/shared/source_shared.h \
    engine/source/sourcelist.h \
    src/model/metertablemodel.h \
    src/model/sourcemodel.h \
    engine/source/standardline.h \
    engine/source/targettrace.h \
    engine/source/union.h \
    engine/generator/generator.h \
    engine/generator/generatorthread.h \
    engine/generator/pinknoise.h \
    engine/generator/outputdevice.h \
    engine/generator/whitenoise.h \
    engine/generator/sinnoise.h \
    engine/generator/sinsweep.h \
    engine/generator/sample.h \
    engine/source/stored.h \
    src/chart/axis.h \
    src/chart/painteditem.h \
    src/chart/type.h \
    engine/source/measurement.h \
    src/common/settings.h \
    src/chart/variablechart.h \
    src/chart/plot.h \
    src/chart/rtaplot.h \
    src/chart/impulseplot.h \
    src/chart/phaseplot.h \
    src/chart/magnitudeplot.h \
    src/chart/xyplot.h \
    engine/math/meter.h \
    engine/math/coherence.h \
    engine/math/averaging.h \
    engine/math/complex.h \
    engine/math/fouriertransform.h \
    engine/math/deconvolution.h \
    engine/math/windowfunction.h \
    engine/math/deconvolution.h \
    engine/container/fifo.h \
    engine/container/circular.h \
    engine/container/array.h

#math
equals(QT_ARCH, "arm64")|equals(QT_ARCH, "arm") {
    message("Building for: ARM ($${QT_ARCH})")
    HEADERS += engine/math/armmath.h
} else {
    message("Building for: x64")
    HEADERS += engine/math/ssemath.h
    SOURCES += engine/math/ssemath.cpp
}

#dialogs
ios: {
    QMAKE_IOS_DEPLOYMENT_TARGET = 12.0
    QMAKE_APPLE_TARGETED_DEVICE_FAMILY = 1,2 #iPhone,iPad
    QMAKE_IOS_DEVICE_ARCHS = "arm64"
    DEFINES += SUPPORT_64_BIT_IOS

    HEADERS += src/filesystem/plugins/iosdialogplugin.h
    SOURCES += src/filesystem/plugins/iosdialogplugin.mm
}

APP_GIT_VERSION = $$system(git --git-dir $$_PRO_FILE_PWD_/.git --work-tree $$_PRO_FILE_PWD_ describe --tags $$system(git --git-dir $$_PRO_FILE_PWD_/.git --work-tree $$_PRO_FILE_PWD_ rev-list --tags --max-count=1))
DEFINES += APP_GIT_VERSION=\\\"$$APP_GIT_VERSION\\\"

#logger
DEFINES += QT_MESSAGELOGCONTEXT

#audio plugins:
macx {
    HEADERS += \
        engine/audio/plugins/coreaudio.h

    SOURCES += \
        engine/audio/plugins/coreaudio.cpp

    LIBS += \
        -framework CoreAudio \
        -framework AudioToolbox
}

ios {
    HEADERS += \
        src/audio/plugins/audiosession.h

    SOURCES += \
    src/audio/plugins/audiosession.mm

    LIBS += \
        -framework AVFoundation
}

win32 {
    HEADERS += \
        engine/audio/plugins/wasapi.h

    SOURCES += \
        engine/audio/plugins/wasapi.cpp

    LIBS += ole32.lib

    exists($$PWD/../asiosdk/*) {
        DEFINES += USE_ASIO
        message("Add ASIO driver Support")

        INCLUDEPATH += \
            $$PWD/../asiosdk/common \
            $$PWD/../asiosdk/host \
            $$PWD/../asiosdk/host/pc

        HEADERS += \
            engine/audio/plugins/asioplugin.h \
            $$PWD/../asiosdk/common/asio.h \
            $$PWD/../asiosdk/common/asiosys.h \
            $$PWD/../asiosdk/host/asiodrivers.h \
            $$PWD/../asiosdk/host/pc/asiolist.h

        SOURCES += \
            engine/audio/plugins/asioplugin.cpp \
            $$PWD/../asiosdk/common/asio.cpp \
            $$PWD/../asiosdk/host/asiodrivers.cpp \
            $$PWD/../asiosdk/host/pc/asiolist.cpp

        LIBS += Advapi32.lib
    }
}

unix:!macx:!ios {
    HEADERS += \
        engine/audio/plugins/alsa.h

    SOURCES += \
        engine/audio/plugins/alsa.cpp

    LIBS += -lasound
}

GRAPH = $$(GRAPH_BACKEND)
isEmpty(GRAPH) {
    GRAPH = "OPENGL"
}

isEqual(GRAPH, "METAL") {
    message("use metal")

    QT += widgets
    DEFINES += GRAPH_METAL

    INCLUDEPATH += src/chart/metal

    HEADERS += \
        src/chart/metal/coherenceseriesnode.h \
        src/chart/metal/groupdelayseriesnode.h \
        src/chart/metal/phasedelayseriesnode.h \
        src/chart/metal/impulseseriesnode.h \
        src/chart/metal/magnitudeseriesnode.h \
        src/chart/metal/phaseseriesnode.h \
        src/chart/metal/seriesnode.h \
        src/chart/metal/spectrogramseriesnode.h \
        src/chart/metal/crestfactorseriesnode.h \
        src/chart/metal/levelseriesnode.h \
        src/chart/metal/nyquistseriesnode.h \
        src/chart/metal/stepseriesnode.h \
        src/chart/metal/xyseriesnode.h \
        src/chart/metal/rtaseriesnode.h \
        src/chart/metal/seriesitem.h \

    SOURCES += \
        src/chart/metal/rtaseriesnode.mm \
        src/chart/metal/coherenceseriesnode.mm \
        src/chart/metal/groupdelayseriesnode.mm \
        src/chart/metal/phasedelayseriesnode.mm \
        src/chart/metal/impulseseriesnode.mm \
        src/chart/metal/magnitudeseriesnode.mm \
        src/chart/metal/phaseseriesnode.mm \
        src/chart/metal/seriesnode.mm \
        src/chart/metal/spectrogramseriesnode.mm \
        src/chart/metal/crestfactorseriesnode.mm \
        src/chart/metal/levelseriesnode.mm \
        src/chart/metal/nyquistseriesnode.mm \
        src/chart/metal/stepseriesnode.mm \
        src/chart/metal/xyseriesnode.mm \
        src/chart/metal/seriesitem.cpp \
        src/chart/metal/plotseriescreator.cpp \

    METAL_SOURCES += \
        src/chart/metal/shaders.metal \

    LIBS += -framework Metal

    macx {
        METAL_SDK = "macosx"
        METAL_STD = "macos-metal1.0"
        METAL_TARGET = "-mmacosx-version-min=10.13"
    }
    ios {
        METAL_SDK = "iphoneos"
        METAL_STD = "ios-metal1.0"
        METAL_TARGET = "-mios-version-min=12.0"
    }

    metal_command = echo "build metal"
    for (METAL_SOURCE, METAL_SOURCES) {
        AIR_FILE = $$basename(METAL_SOURCE)
        AIR_FILE = $$OUT_PWD/$$replace(AIR_FILE, .metal, .air)
        AIR_FILES += $$AIR_FILE
        metal_command += && xcrun -sdk $$METAL_SDK metal $$METAL_TARGET -std=$$METAL_STD -c $$PWD/$$METAL_SOURCE -o $$AIR_FILE
    }
    metal_command += && xcrun -sdk $$METAL_SDK metallib $$AIR_FILES -o $$OUT_PWD/lib.metallib

    metal_target.target = metal
    metal_target.commands = $$metal_command
    QMAKE_EXTRA_TARGETS += metal_target
    PRE_TARGETDEPS += metal

    metal_install.target = metal
    metal_install.files += $$OUT_PWD/lib.metallib
    metal_install.path = Contents/Resources
    metal_install.CONFIG += no_check_exist

    #runs before build
    #QMAKE_BUNDLE_DATA += metal_install

    #QMAKE_POST_LINK and PRE_TARGETDEPS - takes no effect on Xcode projects
    QMAKE_POST_LINK = cp $$OUT_PWD/lib.metallib $$OUT_PWD/OpenSoundMeter.app/Contents/Resources/lib.metallib

    QMAKE_CLEAN += *.air
    QMAKE_CLEAN += *.metallib
}

isEqual(GRAPH, "OPENGL") {
    message("use OpenGL")
    QT += opengl
    DEFINES += GRAPH_OPENGL

    INCLUDEPATH += src/chart/opengl

    HEADERS += \
        src/chart/opengl/seriesfbo.h \
        src/chart/opengl/rtaseriesrenderer.h \
        src/chart/opengl/seriesrenderer.h \
        src/chart/opengl/impulseseriesrenderer.h \
        src/chart/opengl/phaseseriesrenderer.h \
        src/chart/opengl/magnitudeseriesrenderer.h \
        src/chart/opengl/frequencybasedseriesrenderer.h \
        src/chart/opengl/xyseriesrenderer.h \
        src/chart/opengl/coherenceseriesrenderer.h \
        src/chart/opengl/groupdelayseriesrenderer.h \
        src/chart/opengl/phasedelayseriesrenderer.h \
        src/chart/opengl/spectrogramseriesrenderer.h \
        src/chart/opengl/crestfactorseriesrenderer.h \
        src/chart/opengl/nyquistseriesrenderer.h \
        src/chart/opengl/levelseriesrenderer.h \
        src/chart/opengl/stepseriesrenderer.h

    SOURCES += \
        src/chart/opengl/plotseriescreator.cpp \
        src/chart/opengl/seriesfbo.cpp \
        src/chart/opengl/rtaseriesrenderer.cpp \
        src/chart/opengl/seriesrenderer.cpp \
        src/chart/opengl/impulseseriesrenderer.cpp \
        src/chart/opengl/phaseseriesrenderer.cpp \
        src/chart/opengl/magnitudeseriesrenderer.cpp \
        src/chart/opengl/frequencybasedseriesrenderer.cpp \
        src/chart/opengl/xyseriesrenderer.cpp \
        src/chart/opengl/coherenceseriesrenderer.cpp \
        src/chart/opengl/groupdelayseriesrenderer.cpp \
        src/chart/opengl/phasedelayseriesrenderer.cpp \
        src/chart/opengl/spectrogramseriesrenderer.cpp \
        src/chart/opengl/crestfactorseriesrenderer.cpp \
        src/chart/opengl/nyquistseriesrenderer.cpp \
        src/chart/opengl/levelseriesrenderer.cpp \
        src/chart/opengl/stepseriesrenderer.cpp
}

#TODO: finish this
#unix:!macx:!ios {
#    #Add Glibc wrapper for older platforms
#    #./LibcWrapGenerator --target 2.14 --libdir /lib --output libcwrap.h

##    CONFIG += cmdline precompile_header
##    PRECOMPILED_HEADER = ../libcwrap.h
#    QMAKE_CXXFLAGS += -U_FORTIFY_SOURCE -include ../libcwrap.h
#    HEADERS += ../libcwrap.h
#}

# Special rules for deployment on Linux for AppImage
unix:!macx:!ios:CONFIG(release, debug|release) {
    QMAKE_POST_LINK += $$QMAKE_COPY $$PWD/OpenSoundMeter.desktop $$OUT_PWD/OpenSoundMeter_\\"$$APP_GIT_VERSION\\".desktop
    QMAKE_POST_LINK += && $$QMAKE_COPY $$PWD/icons/white.png $$OUT_PWD
    QMAKE_POST_LINK += && $$QMAKE_COPY $$PWD/linuxdeployosm.sh $$OUT_PWD
    QMAKE_POST_LINK += && chmod u+x $$OUT_PWD/linuxdeployosm.sh && $$OUT_PWD/linuxdeployosm.sh $$APP_GIT_VERSION $$PWD $$[QT_INSTALL_BINS]

    QMAKE_CXXFLAGS_RELEASE += -fno-fast-math
}

!isEqual(QT_MAJOR_VERSION, 5):lessThan(QT_MINOR_VERSION, 15) {
    error(OpenSoundMeter $$APP_GIT_VERSION  requires Qt 5.15 or newer but Qt $$[QT_VERSION] was detected.)
}

FORMS +=

#win32:QMAKE_CXXFLAGS += -m64 -msse2
#QMAKE_CXXFLAGS_RELEASE -= -O2
#QMAKE_CXXFLAGS_RELEASE += -Ofast

QMAKE_INFO_PLIST = $$PWD/Info.plist
macx {
    APP_ENTITLEMENTS.files = info.entitlements
    APP_ENTITLEMENTS.path = Contents/Resources
    QMAKE_BUNDLE_DATA += APP_ENTITLEMENTS
}

macx {
    isEqual(GRAPH, "METAL") {
        QMAKE_POST_LINK += &&
    }

    QMAKE_POST_LINK += plutil -replace NSMicrophoneUsageDescription -string \"Audio measurement\" $${TARGET}.app/Contents/Info.plist
}
ios {
    QMAKE_POST_LINK += plutil -replace NSMicrophoneUsageDescription -string \"Audio measurement.\" Info.plist
    ios_icon.files = $$files($$PWD/icons/ios/*.png)
    QMAKE_BUNDLE_DATA += ios_icon
}

DISTFILES += \
    OpenSoundMeter.desktop \
    README.md \
    future.tasks \
    linuxdeployosm.sh \
    list.tasks \
    shaders/coherence.frag \
    shaders/coherence.geom \
    shaders/coherence.vert \
    shaders/fragment.frag \
    shaders/groupdelay.frag \
    shaders/groupdelay.geom \
    shaders/groupdelay.vert \
    shaders/line.geom \
    shaders/logx.vert \
    shaders/magnitude.geom \
    shaders/magnitude.vert \
    shaders/phase.geom \
    shaders/phase.geom \
    shaders/color.frag \
    shaders/magnitude.frag \
    shaders/phase.vert \
    shaders/pos.vert \
    shaders/spectrogram.frag \
    shaders/spectrogram.vert \
    style.astylerc

ICON = icons/white.icns
win32:RC_ICONS = icons/white.ico


pvs_studio.target = pvs
pvs_studio.output = true
pvs_studio.args = --dump-files
pvs_studio.cxxflags = -std=c++1z
pvs_studio.sources = $${SOURCES}
include(PVS-Studio.pri)
