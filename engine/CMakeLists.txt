# SPDX-License-Identifier: GPL-3.0-or-later
#
# The measurement engine (docs/ARCHITECTURE.md §1-2).
#
#   engine_core   everything but the audio client: math, sources, generator...
#   engine_audio  audio::Client and the platform backends
#   engine        both, for anything that uses the engine with real audio
#
# engine_core and engine_audio are separate so that tools/offline-runner can
# link its own audio::Client instead. They need each other (Measurement and
# GeneratorThread call the client; the client uses the device and stream
# types), so `engine` links them as one group.
#
# Not built: common/logger.cpp is the app's message handler (it writes to
# the app's working folder); the engine keeps only log categories
# (ARCHITECTURE.md §2).

set(ENGINE_SOURCES
    abstract/data.cpp
    abstract/levelsdata.cpp

    analysis/bandlevels.cpp
    analysis/bands.cpp
    analysis/levels.cpp
    analysis/quality.cpp
    analysis/timecurves.cpp
    abstract/source.cpp

    audio/deviceinfo.cpp
    audio/format.cpp
    audio/plugin.cpp
    audio/stream.cpp

    common/profiler.cpp
    common/wavfile.cpp

    context/context.cpp

    generator/brownnoise.cpp
    generator/burstnoise.cpp
    generator/generator.cpp
    generator/generatorthread.cpp
    generator/mlsplus.cpp
    generator/mnoise.cpp
    generator/musicnoise.cpp
    generator/outputdevice.cpp
    generator/pinknoise.cpp
    generator/sinburst.cpp
    generator/sinnoise.cpp
    generator/sinsweep.cpp
    generator/wav.cpp
    generator/whitenoise.cpp

    math/averaging.cpp
    math/bessellpf.h
    math/bandpass.cpp
    math/biquad.cpp
    math/coherence.cpp
    math/complex.cpp
    math/deconvolution.cpp
    math/equalloudnesscontour.cpp
    math/fouriertransform.cpp
    math/integration_tree.cpp
    math/leq.cpp
    math/lowpassfilter.cpp
    math/meter.cpp
    math/notch.cpp
    math/weighting.cpp
    math/windowfunction.cpp

    meta/metabase.cpp
    meta/metaequalizer.cpp
    meta/metafilter.cpp
    meta/metameasurement.cpp
    meta/metastored.cpp
    meta/metawindowing.cpp

    monitor/inputmonitor.cpp

    remote/generatorremote.cpp
    remote/item.cpp
    remote/apiproperty.h
    remote/items/groupitem.cpp
    remote/items/measurementitem.cpp
    remote/items/storeditem.cpp
    remote/network.cpp
    remote/remoteclient.cpp
    remote/server.cpp
    remote/tcpreciever.cpp

    shared/source_shared.cpp
    shared/sourcelist_shared.cpp

    source/equalizer.cpp
    source/filtersource.cpp
    source/group.cpp
    source/inputdevice.cpp
    source/measurement.cpp
    source/sourcelist.cpp
    source/sourcewindowing.cpp
    source/standardline.cpp
    source/stored.cpp
    source/targettrace.cpp
    source/union.cpp
)

# SIMD: SSE on x86, NEON (header only, math/armmath.h) on ARM, as in
# OpenSoundMeter.pro.
if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm|aarch64|ARM64)" AND NOT CMAKE_OSX_ARCHITECTURES MATCHES "arm64")
    list(APPEND ENGINE_SOURCES math/ssemath.cpp)
endif()

add_library(engine_core STATIC ${ENGINE_SOURCES})

# The inherited sources include each other by bare file name ("metabase.h",
# "item.h") as well as by path from the engine root; keep both working.
set(ENGINE_INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/meta
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/generator
    ${CMAKE_CURRENT_SOURCE_DIR}/remote
    ${CMAKE_CURRENT_SOURCE_DIR}/source
)
target_include_directories(engine_core PUBLIC ${ENGINE_INCLUDE_DIRS})

target_link_libraries(engine_core PUBLIC Qt6::Core Qt6::Gui Qt6::Network)

# The remote protocol reports the program's version in every message. OSM
# used its latest git tag; this app reports its own version.
target_compile_definitions(engine_core PRIVATE APP_GIT_VERSION="${PROJECT_VERSION}")
app_warnings(engine_core)


# --- audio client and backends ---------------------------------------------

add_library(engine_audio STATIC audio/client.cpp audio/plugins/simulated.cpp)
target_include_directories(engine_audio PUBLIC ${ENGINE_INCLUDE_DIRS})
target_link_libraries(engine_audio PUBLIC Qt6::Core Qt6::Gui)
app_warnings(engine_audio)

if(APPLE)
    target_sources(engine_audio PRIVATE audio/plugins/coreaudio.cpp)
    target_link_libraries(engine_audio PUBLIC "-framework CoreAudio" "-framework AudioToolbox")
elseif(WIN32)
    target_sources(engine_audio PRIVATE audio/plugins/wasapi.cpp)
    target_link_libraries(engine_audio PUBLIC ole32)
    if(APP_ENABLE_ASIO)
        # Steinberg ASIO SDK 2.3.5 under its GPLv3 option, unchanged files in
        # third_party/asiosdk (ARCHITECTURE.md §8). The SDK includes its own
        # headers relative to its root ("host/asiodrivers.h") and to each
        # folder ("asio.h"), so all of them go on the include path.
        #
        # The SDK's sources are a library of their own that does not link Qt.
        # Qt's CMake defines UNICODE for every target that links Qt, and
        # asiolist.cpp passes char strings to the generic Windows calls
        # (RegOpenKey, RegQueryValueEx, CharLowerBuff), which then become the
        # wide-character ones and do not compile. Its headers use char and
        # int32_t only, so the plugin, built with UNICODE, sees the same types.
        # The SDK files get no warning flags: they are not ours to fix.
        set(ASIOSDK ${PROJECT_SOURCE_DIR}/third_party/asiosdk)
        add_library(asiosdk STATIC
            ${ASIOSDK}/common/asio.cpp
            ${ASIOSDK}/host/asiodrivers.cpp
            ${ASIOSDK}/host/pc/asiolist.cpp)
        target_include_directories(asiosdk PUBLIC
            ${ASIOSDK} ${ASIOSDK}/common ${ASIOSDK}/host ${ASIOSDK}/host/pc)
        target_link_libraries(asiosdk PUBLIC ole32 advapi32)
        target_sources(engine_audio PRIVATE audio/plugins/asioplugin.cpp)
        target_compile_definitions(engine_audio PUBLIC USE_ASIO)
        target_link_libraries(engine_audio PRIVATE asiosdk)
    endif()
elseif(UNIX)
    find_package(ALSA REQUIRED)
    target_sources(engine_audio PRIVATE audio/plugins/alsa.cpp)
    target_link_libraries(engine_audio PUBLIC ALSA::ALSA)
endif()


# --- the engine as a whole ---------------------------------------------------

add_library(engine INTERFACE)
add_library(engine::engine ALIAS engine)
# engine_core and engine_audio call each other. GNU ld reads each static
# library once, so it needs them in a group. CMake offers RESCAN only where
# the linker needs it (Linux, BSD, MinGW) and stops with an error elsewhere;
# Apple's ld and MSVC's link.exe search all static libraries anyway.
if(CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED OR CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED)
    target_link_libraries(engine INTERFACE "$<LINK_GROUP:RESCAN,engine_core,engine_audio>")
else()
    target_link_libraries(engine INTERFACE engine_core engine_audio)
endif()

# --- dependency check (docs/ARCHITECTURE.md §1, PLAN.md §1.3 step 8) ---------
# The engine uses Qt Core, Gui (QColor) and Network only: no Qt Quick, QML or
# Widgets. Configuring fails if an engine target links another Qt module;
# cmake/check_engine_sources.sh checks the sources in CI.
foreach(_engine_target engine_core engine_audio)
    get_target_property(_engine_libs ${_engine_target} LINK_LIBRARIES)
    foreach(_engine_lib IN LISTS _engine_libs)
        if(_engine_lib MATCHES "^Qt[0-9]*::" AND NOT _engine_lib MATCHES "^Qt[0-9]*::(Core|Gui|Network)$")
            message(FATAL_ERROR "${_engine_target} links ${_engine_lib}: the engine may use only "
                                "Qt Core, Gui and Network (docs/ARCHITECTURE.md §1)")
        endif()
    endforeach()
endforeach()
