# SPDX-License-Identifier: GPL-3.0-or-later
#
# The QML of the interface (CLAUDE.md rule 5), as the module App.Ui: the
# Theme tokens, the plot views built on App.Charts, and the windows of the
# app (Phase 3) built on App.ViewModels. Executables link app_uiplugin and
# import it with Q_IMPORT_QML_PLUGIN(App_UiPlugin).

set_source_files_properties(Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_library(app_ui STATIC)
qt_add_qml_module(app_ui
    URI App.Ui
    VERSION 1.0
    QML_FILES
        Main.qml
        Theme.qml
        charts/Crosshair.qml
        charts/FrequencyPlotView.qml
        charts/PlotFrame.qml
        charts/PlotPointer.qml
        charts/SpectrogramView.qml
        charts/TimePlotView.qml
        controls/AppDialog.qml
        controls/AppPopup.qml
        controls/AsioLogo.qml
        controls/CalibrationFileDialog.qml
        controls/CommandMenuItem.qml
        controls/FocusRing.qml
        controls/Heading.qml
        controls/Icon.qml
        controls/IconButton.qml
        controls/LevelMeter.qml
        dialogs/AboutDialog.qml
        dialogs/CalibrateSplDialog.qml
        dialogs/CommandPalette.qml
        dialogs/Dialogs.qml
        dialogs/ImportColumnsDialog.qml
    dialogs/ManagePresetsDialog.qml
        dialogs/PreferencesDialog.qml
        dialogs/PresetNameDialog.qml
        dialogs/WavelengthDialog.qml
        dialogs/ShortcutSheet.qml
        setup/SetupChannelsStep.qml
        setup/SetupDelayStep.qml
        setup/SetupInterfaceStep.qml
        setup/SetupLevelStep.qml
        setup/SetupModeStep.qml
        setup/SetupSaveStep.qml
        setup/SetupSheet.qml
        workspace/AppMenuBar.qml
        workspace/Announcer.qml
        workspace/BannerBar.qml
        workspace/ColourPopover.qml
        workspace/CompareBar.qml
        workspace/DecibelBox.qml
        workspace/EmptyState.qml
        workspace/FormLabel.qml
        workspace/Inspector.qml
        workspace/MeasurementInspector.qml
        workspace/PlotSettings.qml
        workspace/RangeDialog.qml
        workspace/PlotSlot.qml
        workspace/PlotStack.qml
        workspace/PlotsEditor.qml
        workspace/QualityBadge.qml
        workspace/ReadoutBox.qml
        workspace/RecentFilesMenu.qml
        workspace/SectionHeader.qml
        workspace/SignalGroup.qml
        workspace/SignalSettings.qml
        workspace/SnapshotInspector.qml
        workspace/SplPanel.qml
        workspace/SplTile.qml
        workspace/StatusBar.qml
        workspace/Toolbar.qml
        workspace/TraceRow.qml
        workspace/TracesPanel.qml
        workspace/ValuesTable.qml
    IMPORTS
        App.Charts
        App.ViewModels
)
target_link_libraries(app_ui PRIVATE app_charts app_chartsplugin app_viewmodels app_viewmodelsplugin
    Qt6::QuickControls2)

# The Lucide icons (third_party/lucide, unchanged), served at
# qrc:/icons/<name>.svg.
set(lucide_dir "${PROJECT_SOURCE_DIR}/third_party/lucide/icons")
file(GLOB lucide_icons CONFIGURE_DEPENDS "${lucide_dir}/*.svg")
qt_add_resources(app_ui "lucide_icons"
    PREFIX "/icons"
    BASE "${lucide_dir}"
    FILES ${lucide_icons}
)

# The app icon (packaging/icons, D78), served at qrc:/app-icon/rigtune-<size>.png:
# the window icon and About. In builds with ASIO, the ASIO Compatible logo
# artwork, unchanged (third_party/asiosdk/logo; ARCHITECTURE.md §8), at
# qrc:/asio/<file>.
set(icon_dir "${PROJECT_SOURCE_DIR}/packaging/icons/png")
file(GLOB app_icons CONFIGURE_DEPENDS "${icon_dir}/*.png")
qt_add_resources(app_ui "app_icon"
    PREFIX "/app-icon"
    BASE "${icon_dir}"
    FILES ${app_icons}
)
if(APP_WITH_ASIO)
    set(asio_logo_dir "${PROJECT_SOURCE_DIR}/third_party/asiosdk/logo")
    qt_add_resources(app_ui "asio_logo"
        PREFIX "/asio"
        BASE "${asio_logo_dir}"
        FILES
            "${asio_logo_dir}/ASIO-compatible-logo-Steinberg-R-white-transparent-RGB.png"
            "${asio_logo_dir}/ASIO-compatible-logo-Steinberg-TM-BW.png"
    )
endif()

add_subdirectory(style)

if(APP_BUILD_TOOLS)
    add_subdirectory(gallery)
endif()
