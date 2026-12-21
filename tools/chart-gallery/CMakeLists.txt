# SPDX-License-Identifier: GPL-3.0-or-later
#
# chart-gallery (PLAN.md §2.2): its QML is the module App.Gallery in
# app/ui/gallery (CLAUDE.md rule 5).

add_executable(chart-gallery
    ${PROJECT_SOURCE_DIR}/app/benchmark/benchmark.cpp ${PROJECT_SOURCE_DIR}/app/benchmark/benchmark.h
    gallery.cpp gallery.h
    main.cpp
)
# The probe moved to app/benchmark and still includes gallery.h.
target_include_directories(chart-gallery PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/app/benchmark)
target_link_libraries(chart-gallery PRIVATE
    engine app_charts app_chartsplugin app_ui app_uiplugin app_gallery app_galleryplugin Qt6::Quick
    Qt6::GuiPrivate)    # QRhi, for the adapter name in --benchmark
app_warnings(chart-gallery)
