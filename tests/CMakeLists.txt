# SPDX-License-Identifier: GPL-3.0-or-later
#
# The measurement test suite (tests/README.md), one executable per area, run
# by CTest. The test code, tolerances and reference data are the same as on
# tests-ci; only the build moved from qmake to CMake.
#
# Each test links the engine library instead of compiling its own list of
# engine files. The code under test is the same objects, built with the same
# flags (cmake/CompilerSettings.cmake).

add_library(test_common INTERFACE)
target_include_directories(test_common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/common)
target_compile_definitions(test_common INTERFACE
    OSM_TEST_REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/reference")
target_link_libraries(test_common INTERFACE engine Qt6::Test)

function(app_add_test name)
    add_executable(${name} ${name}/${name}.cpp ${ARGN})
    target_link_libraries(${name} PRIVATE test_common)
    app_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    # Qt Test writes per-function results; keep the default output so that
    # `ctest -V` shows the totals (PASS / XFAIL / SKIP) of each executable.
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 300)
endfunction()

app_add_test(tst_fouriertransform)
app_add_test(tst_windowfunction)
app_add_test(tst_averaging)
app_add_test(tst_coherence)
app_add_test(tst_deconvolution)
app_add_test(tst_iirfilters)
app_add_test(tst_weighting)
app_add_test(tst_meter)
app_add_test(tst_generators)
app_add_test(tst_filtersource)
app_add_test(tst_threads)
app_add_test(tst_ppobands)
app_add_test(tst_bandlevels)
app_add_test(tst_simulated)
app_add_test(tst_timecurves)
app_add_test(tst_levels)
app_add_test(tst_context)
app_add_test(tst_inputmonitor)
app_add_test(tst_quality)
app_add_test(tst_union)

# The charts (app/charts): their geometry, with no window, and a smoke test
# that draws them in one. The smoke test needs a GPU backend: Qt Quick's
# software backend (all that QT_QPA_PLATFORM=offscreen offers) draws no
# geometry nodes, and the test skips there unless APP_REQUIRE_RHI is set.
# On Linux it runs under xvfb-run when that is installed.
if(APP_BUILD_UI)
    app_add_test(tst_chartgeometry)
    target_link_libraries(tst_chartgeometry PRIVATE app_charts)

    # The view models (app/viewmodels): the Setup thresholds alone, then
    # the view models over the engine and the simulated interface. The
    # second runs in real time for about half a minute.
    app_add_test(tst_setupthresholds)
    target_link_libraries(tst_setupthresholds PRIVATE app_viewmodels)
    app_add_test(tst_viewmodels)
    target_link_libraries(tst_viewmodels PRIVATE app_viewmodels)
    # Undo and redo (DESIGN.md §14) over the same view models; no audio.
    app_add_test(tst_undo)
    target_link_libraries(tst_undo PRIVATE app_viewmodels)
    # The SPL panel and Calibrate SPL (DESIGN.md §7, §16.2, D68).
    app_add_test(tst_spl)
    target_link_libraries(tst_spl PRIVATE app_viewmodels)
    # Presets (DESIGN.md §13, D69); no audio.
    app_add_test(tst_presets)
    target_link_libraries(tst_presets PRIVATE app_viewmodels)
    # Import and export (DESIGN.md §15, D70); no audio.
    app_add_test(tst_import)
    target_link_libraries(tst_import PRIVATE app_viewmodels)
    # OSM 1.5 files (DESIGN.md §15, D67) over the fixtures OSM 1.5.2 wrote.
    app_add_test(tst_osmfiles)
    target_link_libraries(tst_osmfiles PRIVATE app_viewmodels)
    target_compile_definitions(tst_osmfiles PRIVATE
        OSM_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/osm-1.5.2")

    # The Setup assistant through its QML (PLAN.md §3.2): a Qt Quick Test
    # over the app's modules and the simulated interface, in real time for
    # about a minute. The offscreen platform draws no charts (D40), which
    # this test doesn't look at.
    find_package(Qt6 6.12 REQUIRED COMPONENTS QuickTest)
    add_executable(tst_setupflow tst_setupflow/tst_setupflow.cpp)
    target_link_libraries(tst_setupflow PRIVATE test_common Qt6::QuickTest Qt6::QuickControls2
        app_viewmodels app_viewmodelsplugin app_ui app_uiplugin app_style app_styleplugin app_charts
        app_chartsplugin)
    target_compile_definitions(tst_setupflow PRIVATE
        QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tst_setupflow")
    app_warnings(tst_setupflow)
    add_test(NAME tst_setupflow COMMAND tst_setupflow)
    set_tests_properties(tst_setupflow PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 300)

    add_executable(tst_chartrender tst_chartrender/tst_chartrender.cpp)
    target_link_libraries(tst_chartrender PRIVATE test_common app_charts)
    app_warnings(tst_chartrender)
    find_program(XVFB_RUN xvfb-run)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND XVFB_RUN)
        add_test(NAME tst_chartrender
            COMMAND ${XVFB_RUN} -a -s "-screen 0 1280x1024x24" $<TARGET_FILE:tst_chartrender>)
    else()
        add_test(NAME tst_chartrender COMMAND tst_chartrender)
    endif()
    # No D-Bus: the test needs none, and libdbus, which Qt's xcb platform
    # opens on Linux, leaks a buffer that LeakSanitizer reports. And the
    # platform's own window system, even where QT_QPA_PLATFORM=offscreen is
    # set for the other tests (CI sets it for the whole job).
    set_tests_properties(tst_chartrender PROPERTIES
        ENVIRONMENT "DBUS_SESSION_BUS_ADDRESS=disabled:"
        ENVIRONMENT_MODIFICATION "QT_QPA_PLATFORM=unset:"
        TIMEOUT 120)
endif()

# The remote protocol's properties against a committed list (ARCHITECTURE T15).
app_add_test(tst_remoteapi)
target_compile_definitions(tst_remoteapi PRIVATE
    REMOTEAPI_SNAPSHOT="${CMAKE_CURRENT_SOURCE_DIR}/tst_remoteapi/remoteapi.txt")

# The colour contrast of DESIGN.md §9.1 and §17 in both themes (D71):
# Theme.qml's tokens against WCAG 2.1's 4.5:1 for text and 3:1 for
# graphics. Needs a Python 3; without one the check is not registered.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME check_contrast
        COMMAND Python3::Interpreter ${PROJECT_SOURCE_DIR}/cmake/check_contrast.py ${PROJECT_SOURCE_DIR})
endif()

# On Windows, Qt's offscreen platform reads fonts only from Qt's own
# lib/fonts (QFreeTypeFontDatabase), which Qt no longer ships, so the tests
# had no font: text measured nothing and every layout check was moot
# ("QFontDatabase: Cannot find font directory"). They read Windows' fonts
# instead. The app is unaffected: it runs on the windows platform.
if(WIN32)
    get_property(app_tests DIRECTORY PROPERTY TESTS)
    file(TO_CMAKE_PATH "$ENV{SystemRoot}/Fonts" app_windows_fonts)
    set_property(TEST ${app_tests} APPEND PROPERTY ENVIRONMENT "QT_QPA_FONTDIR=${app_windows_fonts}")
endif()
