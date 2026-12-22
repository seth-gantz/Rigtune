# SPDX-License-Identifier: GPL-3.0-or-later
#
# Renders the app icon's SVG to PNGs for packaging/icons/make_icons.py,
# which packs them for each platform. Not part of the app.

add_executable(icon-render main.cpp)
target_link_libraries(icon-render PRIVATE Qt6::Gui Qt6::Svg)
app_warnings(icon-render)
