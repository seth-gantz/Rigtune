// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_APPVIEWMODEL_H
#define APP_APPVIEWMODEL_H

#include <memory>

#include <QHash>
#include <QObject>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include "appearanceviewmodel.h"
#include "bannerviewmodel.h"
#include "commandregistry.h"
#include "compareviewmodel.h"
#include "devicelistviewmodel.h"
#include "generatorviewmodel.h"
#include "importexportviewmodel.h"
#include "layoutviewmodel.h"
#include "presetsviewmodel.h"
#include "sessionviewmodel.h"
#include "setupviewmodel.h"
#include "splviewmodel.h"
#include "statusviewmodel.h"
#include "tracesviewmodel.h"
#include "undoviewmodel.h"

namespace engine {
class Context;
}
class PresetStore;
class Settings;

// The root of the view models (ARCHITECTURE.md §1): it owns the engine
// context, the settings and every view model, registers the commands
// (DESIGN.md §4, §12), and runs start-up and shut-down (§3, ARCHITECTURE
// §8). QML gets it as the window's required `app` property.
class AppViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Made by main()")

    Q_PROPERTY(AppearanceViewModel *appearance READ appearance CONSTANT)
    Q_PROPERTY(BannerViewModel *banners READ banners CONSTANT)
    Q_PROPERTY(CommandRegistry *commands READ commands CONSTANT)
    Q_PROPERTY(CompareViewModel *compare READ compare CONSTANT)
    Q_PROPERTY(DeviceListViewModel *inputs READ inputs CONSTANT)
    Q_PROPERTY(DeviceListViewModel *outputs READ outputs CONSTANT)
    Q_PROPERTY(GeneratorViewModel *generator READ generator CONSTANT)
    Q_PROPERTY(LayoutViewModel *layout READ layout CONSTANT)
    Q_PROPERTY(PresetsViewModel *presets READ presetsViewModel CONSTANT)
    Q_PROPERTY(ImportExportViewModel *importExport READ importExport CONSTANT)
    Q_PROPERTY(SessionViewModel *session READ session CONSTANT)
    Q_PROPERTY(SetupViewModel *setup READ setup CONSTANT)
    Q_PROPERTY(SplViewModel *spl READ spl CONSTANT)
    Q_PROPERTY(StatusViewModel *status READ status CONSTANT)
    Q_PROPERTY(TracesViewModel *traces READ traces CONSTANT)
    Q_PROPERTY(UndoViewModel *undo READ undo CONSTANT)

    Q_PROPERTY(QString appName READ appName CONSTANT)
    Q_PROPERTY(QString versionText READ versionText CONSTANT)   // "Version 0.1.0 (abc1234) · Qt 6.12.1"
    // About (§16.1): the fork's repository, empty until open question 10;
    // whether this build has the ASIO backend (D21); THIRD-PARTY-NOTICES.txt
    Q_PROPERTY(QUrl sourceUrl READ sourceUrl CONSTANT)
    Q_PROPERTY(bool asioBuilt READ asioBuilt CONSTANT)
    Q_PROPERTY(QString noticesText READ noticesText CONSTANT)
    Q_PROPERTY(QUrl logFolder READ logFolder CONSTANT)
    Q_PROPERTY(bool tracesPanelVisible READ tracesPanelVisible WRITE setTracesPanelVisible NOTIFY panelsChanged)
    Q_PROPERTY(bool inspectorVisible READ inspectorVisible WRITE setInspectorVisible NOTIFY panelsChanged)
    Q_PROPERTY(bool inspectorAdvancedOpen READ inspectorAdvancedOpen WRITE setInspectorAdvancedOpen NOTIFY panelsChanged)

public:
    struct Options {
        QString settingsPath;   // empty: the platform's store
        QString dataFolder;     // empty: AppDataLocation
        QString logFolder;      // empty: <dataFolder>/logs
    };

    explicit AppViewModel(const Options &options = {}, QObject *parent = nullptr);
    ~AppViewModel() override;

    engine::Context &context();
    Settings &settings();
    PresetStore &presets();

    AppearanceViewModel *appearance() const;
    BannerViewModel *banners() const;
    CommandRegistry *commands() const;
    CompareViewModel *compare() const;
    SplViewModel *spl() const;
    DeviceListViewModel *inputs() const;
    DeviceListViewModel *outputs() const;
    GeneratorViewModel *generator() const;
    LayoutViewModel *layout() const;
    PresetsViewModel *presetsViewModel() const;
    ImportExportViewModel *importExport() const;
    SessionViewModel *session() const;
    SetupViewModel *setup() const;
    StatusViewModel *status() const;
    TracesViewModel *traces() const;
    UndoViewModel *undo() const;

    QString appName() const;
    QString versionText() const;
    QUrl sourceUrl() const;
    bool asioBuilt() const;
    QString noticesText() const;
    QUrl logFolder() const;
    bool tracesPanelVisible() const;
    void setTracesPanelVisible(bool visible);
    bool inspectorVisible() const;
    void setInspectorVisible(bool visible);
    bool inspectorAdvancedOpen() const;
    void setInspectorAdvancedOpen(bool open);

    // §3: Setup on the first launch; later, the last session or the
    // start-up preset. Call once the window shows.
    Q_INVOKABLE void startUp();
    // Before the event loop ends (aboutToQuit): measurements and the test
    // signal stop while the backends can still close their streams
    // (ARCHITECTURE.md §8), and the session is kept for the next start.
    void shutDown();

    Q_INVOKABLE void resetAverages();          // R: averages and clip latches
    Q_INVOKABLE void startStop();              // Space

signals:
    // A command that needs the interface: a dialog, an in-place editor or
    // a panel ("file.open", "edit.rename", "help.about"...).
    void uiAction(QString id);
    void panelsChanged();

private:
    void registerCommands();
    void connectRefresh();
    void showEngineMessage(const QString &title, const QString &text);
    void showNotConnected(const QString &name);   // §3's banner
    void checkDevices();                           // §3: an interface lost while measuring
    void showDisconnected(const QString &deviceId);
    void updateSplBanner();                        // §5.9: SPL not calibrated

    std::unique_ptr<engine::Context> m_context;
    std::unique_ptr<Settings> m_settings;
    std::unique_ptr<PresetStore> m_presets;
    QString m_logFolder;

    AppearanceViewModel *m_appearance;
    BannerViewModel *m_banners;
    CommandRegistry *m_commands;
    DeviceListViewModel *m_inputs;
    DeviceListViewModel *m_outputs;
    GeneratorViewModel *m_generator;
    LayoutViewModel *m_layout;
    TracesViewModel *m_traces;
    UndoViewModel *m_undo;
    CompareViewModel *m_compare;
    SplViewModel *m_spl;
    PresetsViewModel *m_presetsViewModel;
    ImportExportViewModel *m_importExport;
    bool m_splBannerWanted = false;
    QHash<QString, QString> m_deviceNames;   // every input interface seen, by id, for a lost one's name
    StatusViewModel *m_status;
    SetupViewModel *m_setup;
    SessionViewModel *m_session;

    bool m_tracesPanel = true;
    bool m_inspector = true;
    bool m_shutDown = false;
};

#endif // APP_APPVIEWMODEL_H
