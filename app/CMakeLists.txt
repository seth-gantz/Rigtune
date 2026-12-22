# SPDX-License-Identifier: GPL-3.0-or-later
#
# The interface (docs/ARCHITECTURE.md §1):
#   charts/      chart items in C++ (App.Charts)
#   persistence/ and platform/: settings, session files, presets, CPU use
#                (app_services, no QML)
#   benchmark/   the --benchmark probe (app_benchmark)
#   viewmodels/  everything QML talks to (App.ViewModels)
#   ui/          the QML (App.Ui)
#   main.cpp     the executable

add_subdirectory(charts)

add_library(app_services STATIC
    persistence/importfile.cpp persistence/importfile.h
    persistence/osmfile.cpp persistence/osmfile.h
    persistence/presetstore.cpp persistence/presetstore.h
    persistence/sessionfile.cpp persistence/sessionfile.h
    persistence/settings.cpp persistence/settings.h
    platform/cpumeter.cpp platform/cpumeter.h
)
target_include_directories(app_services PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(app_services PUBLIC
    APP_ID="${APP_ID}"
    APP_NAME="${APP_NAME}"
    APP_VERSION="${PROJECT_VERSION}")
# engine: the OSM file check knows its enums (persistence/osmfile.cpp)
target_link_libraries(app_services PUBLIC Qt6::Core PRIVATE engine)
app_warnings(app_services)

add_subdirectory(viewmodels)
add_subdirectory(ui)

# --benchmark (PLAN.md §2.4, §3.3), for the app and chart-gallery
add_library(app_benchmark STATIC benchmark/benchmark.cpp benchmark/benchmark.h)
target_include_directories(app_benchmark PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/benchmark)
target_link_libraries(app_benchmark PUBLIC app_charts Qt6::Quick
    PRIVATE Qt6::GuiPrivate)    # QRhi, for the adapter name
app_warnings(app_benchmark)

# The app. It registers only view models and chart items (ARCHITECTURE T1):
# the QML modules App.ViewModels, App.Charts and App.Ui, compiled ahead of
# time by qmlcachegen.
qt_add_executable(app_executable WIN32 MACOSX_BUNDLE main.cpp)
# RigTune.app and RigTune.exe; rigtune on Linux, as executables there are
# named (D77)
if(APPLE OR WIN32)
    set_target_properties(app_executable PROPERTIES OUTPUT_NAME "${APP_NAME}")
else()
    set_target_properties(app_executable PROPERTIES OUTPUT_NAME "${APP_ID}")
endif()
target_link_libraries(app_executable PRIVATE
    app_services app_viewmodels app_viewmodelsplugin app_ui app_uiplugin app_style app_styleplugin
    app_charts app_chartsplugin
    app_benchmark Qt6::Quick Qt6::QuickControls2 Qt6::Svg)
target_compile_definitions(app_executable PRIVATE APP_DESKTOP_ID="${APP_LINUX_ID}")
app_warnings(app_executable)

# What the packages need (PLAN.md Phase 5, packaging/README.md): the icon,
# the bundle's Info.plist, the Windows version resource, and an install
# tree that the platform's deployment tool then completes.
set(packaging "${PROJECT_SOURCE_DIR}/packaging")
if(APPLE)
    if(CMAKE_OSX_DEPLOYMENT_TARGET)
        set(APP_MINIMUM_SYSTEM "<key>LSMinimumSystemVersion</key>\n    <string>${CMAKE_OSX_DEPLOYMENT_TARGET}</string>")
    else()
        set(APP_MINIMUM_SYSTEM "")
    endif()
    configure_file("${packaging}/macos/Info.plist.in" "${CMAKE_CURRENT_BINARY_DIR}/Info.plist" @ONLY)
    set_target_properties(app_executable PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/Info.plist")
    target_sources(app_executable PRIVATE "${packaging}/icons/rigtune.icns")
    set_source_files_properties("${packaging}/icons/rigtune.icns" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    install(TARGETS app_executable BUNDLE DESTINATION .)
    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION "${APP_NAME}.app/Contents/Resources" RENAME LICENSE.txt)
    install(FILES "${PROJECT_BINARY_DIR}/THIRD-PARTY-NOTICES.txt" DESTINATION "${APP_NAME}.app/Contents/Resources")
elseif(WIN32)
    string(REPLACE "." "," APP_VERSION_COMMAS "${PROJECT_VERSION}")
    set(APP_ICO "${packaging}/icons/rigtune.ico")
    configure_file("${packaging}/windows/rigtune.rc.in" "${CMAKE_CURRENT_BINARY_DIR}/rigtune.rc" @ONLY)
    target_sources(app_executable PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/rigtune.rc")
    install(TARGETS app_executable RUNTIME DESTINATION .)
    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION . RENAME LICENSE.txt)
    install(FILES "${PROJECT_BINARY_DIR}/THIRD-PARTY-NOTICES.txt" DESTINATION .)
else()
    set(CMAKE_INSTALL_DOCDIR "share/doc/${APP_ID}")
    # AppStream's developer: the identifier without the app ("io.github.<owner>")
    string(REGEX REPLACE "\\.[^.]+$" "" APP_DEVELOPER_ID "${APP_LINUX_ID}")
    include(GNUInstallDirs)
    # the build date (or SOURCE_DATE_EPOCH), as AppStream asks for a release date
    string(TIMESTAMP APP_RELEASE_DATE "%Y-%m-%d" UTC)
    configure_file("${packaging}/linux/rigtune.desktop.in"
        "${CMAKE_CURRENT_BINARY_DIR}/${APP_LINUX_ID}.desktop" @ONLY)
    configure_file("${packaging}/linux/rigtune.metainfo.xml.in"
        "${CMAKE_CURRENT_BINARY_DIR}/${APP_LINUX_ID}.metainfo.xml" @ONLY)
    install(TARGETS app_executable RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${APP_LINUX_ID}.desktop"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${APP_LINUX_ID}.metainfo.xml"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/metainfo")
    foreach(size 16 24 32 48 64 128 256 512)
        install(FILES "${packaging}/icons/png/rigtune-${size}.png"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps"
            RENAME "${APP_LINUX_ID}.png")
    endforeach()
    install(FILES "${packaging}/icons/rigtune.svg"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps"
        RENAME "${APP_LINUX_ID}.svg")
    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION "${CMAKE_INSTALL_DOCDIR}" RENAME LICENSE.txt)
    install(FILES "${PROJECT_BINARY_DIR}/THIRD-PARTY-NOTICES.txt" DESTINATION "${CMAKE_INSTALL_DOCDIR}")
endif()
