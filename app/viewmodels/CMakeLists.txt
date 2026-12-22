# SPDX-License-Identifier: GPL-3.0-or-later
#
# The view models (docs/ARCHITECTURE.md §1 rule 2), as the QML module
# App.ViewModels. QML reaches the engine only through these. A static
# library: the executable links app_viewmodelsplugin, and tests link
# app_viewmodels to drive the view models from C++.

qt_add_library(app_viewmodels STATIC)
qt_add_qml_module(app_viewmodels
    URI App.ViewModels
    VERSION 1.0
    SOURCES
        appearanceviewmodel.cpp appearanceviewmodel.h
        appviewmodel.cpp appviewmodel.h
        bannerviewmodel.cpp bannerviewmodel.h
        commandregistry.cpp commandregistry.h
        compareviewmodel.cpp compareviewmodel.h
        devicelistviewmodel.cpp devicelistviewmodel.h
        format.cpp format.h
        generatorviewmodel.cpp generatorviewmodel.h
        importexportviewmodel.cpp importexportviewmodel.h
        layoutviewmodel.cpp layoutviewmodel.h
        presetsviewmodel.cpp presetsviewmodel.h
        sessionviewmodel.cpp sessionviewmodel.h
        setupthresholds.cpp setupthresholds.h
        setupviewmodel.cpp setupviewmodel.h
        splviewmodel.cpp splviewmodel.h
        statusviewmodel.cpp statusviewmodel.h
        traceviewmodel.cpp traceviewmodel.h
        tracesviewmodel.cpp tracesviewmodel.h
        undoviewmodel.cpp undoviewmodel.h
        wavelengthviewmodel.cpp wavelengthviewmodel.h
    IMPORTS
        App.Charts
)
target_include_directories(app_viewmodels PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(app_viewmodels PUBLIC engine app_services app_charts Qt6::Quick)
target_compile_definitions(app_viewmodels PRIVATE
    APP_SOURCE_URL="${APP_SOURCE_URL}"
    APP_COMMIT="${APP_COMMIT}")

# About ▸ Third-party notices shows the file the packages include
# (cmake/Notices.cmake), served at qrc:/notices/THIRD-PARTY-NOTICES.txt.
app_write_notices("${PROJECT_BINARY_DIR}/THIRD-PARTY-NOTICES.txt" ${APP_WITH_ASIO})
qt_add_resources(app_viewmodels "notices"
    PREFIX "/notices"
    BASE "${PROJECT_BINARY_DIR}"
    FILES "${PROJECT_BINARY_DIR}/THIRD-PARTY-NOTICES.txt"
)
app_warnings(app_viewmodels)
app_warnings(app_viewmodelsplugin)
