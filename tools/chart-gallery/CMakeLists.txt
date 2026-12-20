# SPDX-License-Identifier: GPL-3.0-or-later
#
# chart-gallery (PLAN.md §2.2): its QML is the module App.Gallery in
# app/ui/gallery (CLAUDE.md rule 5).

add_executable(chart-gallery
    benchmark.cpp benchmark.h
    gallery.cpp gallery.h
    main.cpp
)
target_link_libraries(chart-gallery PRIVATE
    engine app_charts app_chartsplugin app_ui app_uiplugin app_gallery app_galleryplugin Qt6::Quick
    Qt6::GuiPrivate)    # QRhi, for the adapter name in --benchmark
app_warnings(chart-gallery)
