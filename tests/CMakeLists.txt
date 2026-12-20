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

# The band grouping still lives with the old charts (src/chart) until T19
# moves it into the engine; this test compiles it directly, as on tests-ci.
app_add_test(tst_ppobands ${PROJECT_SOURCE_DIR}/src/chart/frequencybasedserieshelper.cpp)
target_include_directories(tst_ppobands PRIVATE ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/src/chart)

# The remote protocol's properties against a committed list (ARCHITECTURE T15).
app_add_test(tst_remoteapi)
target_compile_definitions(tst_remoteapi PRIVATE
    REMOTEAPI_SNAPSHOT="${CMAKE_CURRENT_SOURCE_DIR}/tst_remoteapi/remoteapi.txt")
