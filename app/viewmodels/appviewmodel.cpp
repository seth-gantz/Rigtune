// SPDX-License-Identifier: GPL-3.0-or-later
#include "appviewmodel.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QStandardPaths>
#include <QtGlobal>

#include "audio/client.h"
#include "context/context.h"
#include "monitor/inputmonitor.h"
#include "persistence/presetstore.h"
#include "persistence/settings.h"
#include "source/measurement.h"
#include "source/sourcelist.h"

AppViewModel::AppViewModel(const Options &options, QObject *parent)
    : QObject(parent),
      m_context(std::make_unique<engine::Context>()),
      m_settings(std::make_unique<Settings>(options.settingsPath))
{
    const QString data = options.dataFolder.isEmpty()
                             ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                             : options.dataFolder;
    m_presets = std::make_unique<PresetStore>(QDir(data).filePath(QStringLiteral("presets")));
    m_logFolder = options.logFolder.isEmpty() ? QDir(data).filePath(QStringLiteral("logs")) : options.logFolder;

    m_appearance = new AppearanceViewModel(*m_settings, this);
    m_banners = new BannerViewModel(this);
    m_commands = new CommandRegistry(*m_settings, this);
    m_inputs = new DeviceListViewModel(m_context->audio(), DeviceListViewModel::Inputs, this);
    m_outputs = new DeviceListViewModel(m_context->audio(), DeviceListViewModel::Outputs, this);
    m_generator = new GeneratorViewModel(m_context->generator(), *m_settings, *m_outputs, this);
    m_layout = new LayoutViewModel(*m_settings, this);
    m_traces = new TracesViewModel(m_context->sources(), *m_appearance, *m_inputs, this);
    m_undo = new UndoViewModel(this);
    m_traces->setUndo(m_undo);
    m_compare = new CompareViewModel(*m_traces, this);
    m_spl = new SplViewModel(*m_traces, *m_settings, this);
    m_presetsViewModel = new PresetsViewModel(*m_presets, *m_settings, m_context->audio(), *m_traces, *m_layout,
                                              *m_spl, *m_generator, *m_inputs, this);
    m_importExport = new ImportExportViewModel(*m_traces, this);
    m_status = new StatusViewModel(m_context->inputMonitor(), *m_traces, *m_generator, *m_inputs, this);
    m_setup = new SetupViewModel(m_context->audio(), m_context->inputMonitor(), *m_traces, *m_generator, *m_inputs,
                                 *m_outputs, *m_layout, *m_appearance, *m_settings, *m_presets, this);
    m_session = new SessionViewModel(m_context->sources(), *m_traces, *m_layout, *m_banners, *m_settings, data, this);

    // Setup has the input monitor to itself while it is open.
    connect(m_setup, &SetupViewModel::openChanged, this, [this]() {
        m_status->setSuspended(m_setup->isOpen());
    });
    // D63 (PLAN.md open question 19): the seconds before Play and its
    // fade-in would stay in the transfer functions' low-pass averages for
    // tens of seconds, as in Setup (D58)
    connect(m_generator, &GeneratorViewModel::fadeInFinished, m_traces,
            &TracesViewModel::resetTransferFunctionAverages);
    connect(m_context.get(), &engine::Context::message, this, &AppViewModel::showEngineMessage);
    connect(m_traces, &TracesViewModel::message, this, [this](const QString &text) {
        m_banners->show(QStringLiteral("traces"), text);
    });
    connect(m_session, &SessionViewModel::interfaceMissing, this, &AppViewModel::showNotConnected);
    connect(m_inputs, &DeviceListViewModel::devicesChanged, this, &AppViewModel::checkDevices);
    checkDevices();   // the names of the interfaces there now
    connect(m_presetsViewModel, &PresetsViewModel::interfaceMissing, this, &AppViewModel::showNotConnected);
    connect(m_presetsViewModel, &PresetsViewModel::message, this, [this](const QString &text) {
        m_banners->show(QStringLiteral("preset"), text, BannerViewModel::Warning);
    });
    connect(m_importExport, &ImportExportViewModel::message, this, [this](const QString &text) {
        m_banners->show(QStringLiteral("import"), text, BannerViewModel::Warning);
    });
    connect(m_commands, &CommandRegistry::message, this, [this](const QString &text) {
        m_banners->show(QStringLiteral("export"), text, BannerViewModel::Warning);
    });
    // Setup saves I/O presets through the store
    connect(m_setup, &SetupViewModel::presetsChanged, m_presetsViewModel, &PresetsViewModel::changed);
    connect(m_spl, &SplViewModel::sourceChanged, this, &AppViewModel::updateSplBanner);
    connect(m_spl, &SplViewModel::calibratedChanged, this, &AppViewModel::updateSplBanner);
    connect(m_layout, &LayoutViewModel::layoutChanged, this, &AppViewModel::updateSplBanner);

    registerCommands();
    connectRefresh();
    updateSplBanner();
}

AppViewModel::~AppViewModel()
{
    shutDown();
    // The view models hold references into the context and the settings,
    // which, as members, would go before ~QObject deletes its children:
    // delete them first, newest first.
    // The history first: its steps may hold deleted traces.
    const QList<QObject *> owned{m_undo,      m_compare, m_importExport, m_presetsViewModel, m_spl, m_session, m_setup, m_status, m_traces,
                                 m_layout,    m_generator, m_outputs, m_inputs, m_commands, m_banners,
                                 m_appearance};
    qDeleteAll(owned);
}

engine::Context &AppViewModel::context()
{
    return *m_context;
}

Settings &AppViewModel::settings()
{
    return *m_settings;
}

PresetStore &AppViewModel::presets()
{
    return *m_presets;
}

AppearanceViewModel *AppViewModel::appearance() const
{
    return m_appearance;
}

BannerViewModel *AppViewModel::banners() const
{
    return m_banners;
}

CommandRegistry *AppViewModel::commands() const
{
    return m_commands;
}

DeviceListViewModel *AppViewModel::inputs() const
{
    return m_inputs;
}

DeviceListViewModel *AppViewModel::outputs() const
{
    return m_outputs;
}

GeneratorViewModel *AppViewModel::generator() const
{
    return m_generator;
}

LayoutViewModel *AppViewModel::layout() const
{
    return m_layout;
}

PresetsViewModel *AppViewModel::presetsViewModel() const
{
    return m_presetsViewModel;
}

ImportExportViewModel *AppViewModel::importExport() const
{
    return m_importExport;
}

SessionViewModel *AppViewModel::session() const
{
    return m_session;
}

SetupViewModel *AppViewModel::setup() const
{
    return m_setup;
}

StatusViewModel *AppViewModel::status() const
{
    return m_status;
}

TracesViewModel *AppViewModel::traces() const
{
    return m_traces;
}

UndoViewModel *AppViewModel::undo() const
{
    return m_undo;
}

CompareViewModel *AppViewModel::compare() const
{
    return m_compare;
}

SplViewModel *AppViewModel::spl() const
{
    return m_spl;
}

QString AppViewModel::appName() const
{
    return QStringLiteral(APP_NAME);
}

QString AppViewModel::versionText() const
{
    // APP_COMMIT: set by the release workflow, empty in other builds
    const QString commit = QStringLiteral(APP_COMMIT);
    const QString version = commit.isEmpty() ? QStringLiteral(APP_VERSION)
                                             : QStringLiteral(APP_VERSION " (%1)").arg(commit);
    return tr("Version %1 · Qt %2").arg(version, QString::fromLatin1(qVersion()));
}

QUrl AppViewModel::sourceUrl() const
{
    return QUrl(QStringLiteral(APP_SOURCE_URL));
}

bool AppViewModel::asioBuilt() const
{
#ifdef USE_ASIO
    return true;
#else
    return false;
#endif
}

QString AppViewModel::noticesText() const
{
    QFile file(QStringLiteral(":/notices/THIRD-PARTY-NOTICES.txt"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

QUrl AppViewModel::logFolder() const
{
    return QUrl::fromLocalFile(m_logFolder);
}

bool AppViewModel::tracesPanelVisible() const
{
    return m_tracesPanel;
}

void AppViewModel::setTracesPanelVisible(bool visible)
{
    if (m_tracesPanel != visible) {
        m_tracesPanel = visible;
        emit panelsChanged();
        m_commands->refresh();
    }
}

bool AppViewModel::inspectorVisible() const
{
    return m_inspector;
}

void AppViewModel::setInspectorVisible(bool visible)
{
    if (m_inspector != visible) {
        m_inspector = visible;
        emit panelsChanged();
        m_commands->refresh();
    }
}

bool AppViewModel::inspectorAdvancedOpen() const
{
    return m_settings->inspectorAdvancedOpen();
}

void AppViewModel::setInspectorAdvancedOpen(bool open)
{
    if (open != inspectorAdvancedOpen()) {
        m_settings->setInspectorAdvancedOpen(open);
        emit panelsChanged();
    }
}

void AppViewModel::startUp()
{
    if (!m_settings->setupDone()) {
        m_session->startUp();
        m_setup->start(true);
        return;
    }
    const bool restored = m_session->startUp();
    if (m_session->recoveryAvailable()) {
        return;   // the recovery dialog decides
    }
    const auto preset = m_settings->startupPreset();
    if (!restored && !preset.isEmpty()) {
        m_presetsViewModel->loadIo(preset);   // a missing interface shows its banner
        m_undo->clear();                      // starting is not an edit
        m_session->setModified(false);
        if (m_banners->contains(QStringLiteral("device"))) {
            return;
        }
    }
    // §3: the interface of each live measurement must be connected.
    for (const auto &device : m_traces->liveDevices()) {
        if (m_inputs->indexOf(device) < 0) {
            showNotConnected(device);
            return;
        }
    }
    if (m_traces->liveCount() > 0) {
        m_banners->show(QStringLiteral("start"),
                        preset.isEmpty() ? tr("Press Start (Space) to measure.")
                                         : tr("Press Start (Space) to measure with %1.").arg(preset));
    }
}

void AppViewModel::shutDown()
{
    if (m_shutDown) {
        return;
    }
    m_shutDown = true;
    m_setup->close();
    m_generator->stop();
    m_session->shutDown();
    m_traces->stopAll();
    m_context->inputMonitor().close();
    m_settings->sync();
}

void AppViewModel::resetAverages()
{
    m_traces->resetAverages();
    m_status->resetClip();
    m_spl->reset();   // §7: R clears Leq and peak holds too
}

void AppViewModel::startStop()
{
    if (m_traces->measuring()) {
        m_traces->stopAll();
    } else {
        m_traces->startAll();
        m_banners->hide(QStringLiteral("start"));
    }
}

void AppViewModel::showEngineMessage(const QString &title, const QString &text)
{
    // Engine errors become banners in plain language (§5.9); their text
    // is OSM's, which names the source.
    m_banners->show(QStringLiteral("engine"), title.isEmpty() ? text : QStringLiteral("%1: %2").arg(title, text),
                    BannerViewModel::Warning);
}

void AppViewModel::registerCommands()
{
    using Command = CommandRegistry::Command;
    const QString file = tr("File"), edit = tr("Edit"), measure = tr("Measure"), signal = tr("Signal"),
                  view = tr("View"), help = tr("Help");
    const QString measuringGroup = tr("Measuring"), signalGroup = tr("Test signal"), tracesGroup = tr("Traces"),
                  plotsGroup = tr("Plots"), sessionGroup = tr("Session"), appGroup = tr("App");
    auto ui = [this](const QString &id) {
        return [this, id]() {
            emit uiAction(id);
        };
    };
    auto hasCurrent = [this]() {
        return m_traces->currentIndex() >= 0;
    };
    auto selectTrace = []() {
        return tr("Select a trace first.");
    };

    // File
    m_commands->add({"file.new", tr("New session"), file, sessionGroup, {"Ctrl+N"}, ui("file.new")});
    m_commands->add({"file.open", tr("Open…"), file, sessionGroup, {"Ctrl+O"}, ui("file.open")});
    m_commands->add({"file.save", tr("Save"), file, sessionGroup, {"Ctrl+S"}, [this]() {
                         if (!m_session->save()) {
                             emit uiAction("file.saveAs");
                         }
                     }});
    m_commands->add({"file.saveAs", tr("Save as…"), file, sessionGroup, {"Ctrl+Shift+S"}, ui("file.saveAs")});
    m_commands->add({"file.import", tr("Import…"), file, sessionGroup, {"Ctrl+I"}, ui("file.import")});
    auto exportItem = [&](const QString &id, const QString &text, const QString &menuText) {
        Command command{id, text, file, {}, {}, ui(id)};
        command.submenu = tr("Export");
        command.menuText = menuText;
        return command;
    };
    // §15: the current trace, if it is a snapshot
    auto snapshot = exportItem("file.exportSnapshot", tr("Export snapshot…"), tr("Snapshot…"));
    snapshot.enabled = [this]() {
        return !m_importExport->exportFormats(m_traces->currentIndex()).isEmpty();
    };
    snapshot.reason = []() {
        return tr("Select a snapshot first.");
    };
    m_commands->add(snapshot);
    // Names the file format, as D15 allows.
    m_commands->add(exportItem("file.exportOsm", tr("Export session as OSM 1.5 file…"), tr("Session as OSM 1.5 file…")));
    m_commands->add(exportItem("file.exportImage", tr("Export plot image…"), tr("Plot image…")));
    m_commands->add({"file.clearRecent", tr("Clear recent files"), {}, {}, {}, [this]() {
                         m_session->clearRecentFiles();
                     }});
    m_commands->add({"file.quit", tr("Quit"), file, appGroup, {"Ctrl+Q"}, ui("file.quit")});

    // Edit
    {
        // §14: the menu names the step.
        Command undo{"edit.undo", tr("Undo"), edit, sessionGroup, {"Ctrl+Z"}, [this]() {
                         m_undo->undo();
                     }};
        undo.enabled = [this]() {
            return m_undo->canUndo();
        };
        undo.reason = []() {
            return tr("Nothing to undo.");
        };
        undo.liveText = [this]() {
            return m_undo->undoText();
        };
        m_commands->add(undo);
        Command redo{"edit.redo", tr("Redo"), edit, sessionGroup, {"Ctrl+Shift+Z"}, [this]() {
                         m_undo->redo();
                     }};
#ifdef Q_OS_WIN
        redo.shortcuts << "Ctrl+Y";
#endif
        redo.enabled = [this]() {
            return m_undo->canRedo();
        };
        redo.reason = []() {
            return tr("Nothing to redo.");
        };
        redo.liveText = [this]() {
            return m_undo->redoText();
        };
        m_commands->add(redo);
    }
    {
        Command rename{"edit.rename", tr("Rename"), edit, tracesGroup, {"F2"}, ui("edit.rename")};
        rename.enabled = hasCurrent;
        rename.reason = selectTrace;
        m_commands->add(rename);
        Command duplicate{"edit.duplicate", tr("Duplicate"), edit, tracesGroup, {"Ctrl+D"}, [this]() {
                              m_traces->duplicate(m_traces->currentIndex());
                          }};
        duplicate.enabled = hasCurrent;
        duplicate.reason = selectTrace;
        m_commands->add(duplicate);
        Command remove{"edit.delete", tr("Delete"), edit, tracesGroup, {"Delete", "Backspace"}, ui("edit.delete")};
        remove.enabled = [this]() {
            return m_traces->selectionCount() > 0;
        };
        remove.reason = selectTrace;
        m_commands->add(remove);
        Command all{"edit.selectAll", tr("Select all traces"), edit, tracesGroup, {}, [this]() {
                        m_traces->selectAll();
                    }};
        all.sheetText = tr("Select all traces (Traces panel focused)");
        all.sheetKeys = {"Ctrl+A"};
        m_commands->add(all);
        m_commands->add({"edit.preferences", tr("Preferences…"), edit, appGroup, {"Ctrl+,"},
                         ui("edit.preferences")});
    }

    // Measure
    {
        Command startCommand{"measure.startStop", tr("Start / Stop"), measure, measuringGroup, {"Space"}, [this]() {
                              this->startStop();
                          }};
        startCommand.enabled = [this]() {
            return m_traces->liveCount() > 0;
        };
        startCommand.reason = []() {
            return tr("Add a measurement first.");
        };
        startCommand.sheetText = tr("Start / stop measuring");
        startCommand.checked = [this]() {
            return m_traces->measuring();
        };
        m_commands->add(startCommand);

        Command add{"measure.new", tr("New measurement"), measure, measuringGroup, {"Ctrl+Shift+N"}, [this]() {
                        m_traces->newMeasurement();
                    }};
        add.enabled = [this]() {
            return m_inputs->rowCount() > 0;
        };
        add.reason = []() {
            return tr("No audio interface was found.");
        };
        m_commands->add(add);

        auto anyLive = [this]() {
            return m_traces->liveCount() > 0;
        };
        auto noLive = []() {
            return tr("Needs a live measurement.");
        };
        Command store{"measure.store", tr("Store snapshot"), measure, measuringGroup, {"S"}, [this]() {
                          m_traces->storeSelectedOrAll();
                      }};
        store.enabled = anyLive;
        store.reason = noLive;
        store.sheetText = tr("Store snapshot / store all live measurements");
        store.sheetKeys = {"S", "Shift+S"};
        m_commands->add(store);
        Command storeAll{"measure.storeAll", tr("Store all live measurements"), measure, {}, {"Shift+S"}, [this]() {
                             m_traces->storeAllLive();
                         }};
        storeAll.enabled = anyLive;
        storeAll.reason = noLive;
        m_commands->add(storeAll);

        Command reset{"measure.reset", tr("Reset averages"), measure, measuringGroup, {"R"}, [this]() {
                          resetAverages();
                      }};
        reset.sheetText = tr("Reset averages, peak holds and Leq");
        m_commands->add(reset);

        Command delay{"measure.findDelay", tr("Find delay"), measure, measuringGroup, {"D"}, [this]() {
                          m_traces->current()->measurement()->findDelay();
                      }};
        delay.enabled = [this]() {
            const int row = m_traces->currentIndex();
            return m_traces->measurement(row) && !m_traces->isRtaOnly(row);
        };
        delay.reason = []() {
            return tr("Needs a measurement with a reference.");
        };
        delay.sheetText = tr("Find delay for the selected measurement");
        m_commands->add(delay);

        Command average{"measure.average", tr("Average selected traces"), measure, {}, {}, [this]() {
                            m_traces->averageSelected();
                        }};
        average.enabled = [this]() {
            return m_traces->selectionCount() >= 2;
        };
        average.reason = []() {
            return tr("Select two or more traces.");
        };
        m_commands->add(average);
        // §8: with another number selected, the bar asks for the two.
        Command compare{"measure.compare", tr("Compare selected traces"), measure, tracesGroup, {"C"}, [this]() {
                            m_compare->start();
                        }};
        compare.sheetText = tr("Compare the two selected traces");
        m_commands->add(compare);
        Command cycle{"compare.show", tr("Compare: both, before, after"), {}, tracesGroup, {"B"}, [this]() {
                          m_compare->cycleShow();
                      }};
        cycle.enabled = [this]() {
            return m_compare->active() && m_compare->ready();
        };
        cycle.reason = []() {
            return tr("Compare two traces first.");
        };
        cycle.sheetText = tr("Compare: show both, before, after");
        m_commands->add(cycle);
        // Esc is listed on the sheet only: the compare bar handles it, after
        // a rename field, a pinned crosshair or a popover has had it (D66).
        Command leave{"compare.done", tr("Leave Compare"), {}, tracesGroup, {}, {}};
        leave.sheetKeys = {"Esc"};
        m_commands->add(leave);
        Command calibrate{"measure.calibrate", tr("Calibrate SPL…"), measure, {}, {}, ui("measure.calibrate")};
        calibrate.enabled = [this]() {
            return m_spl->hasSource();
        };
        calibrate.reason = []() {
            return tr("Add a measurement first.");
        };
        calibrate.keywords = tr("calibrator 94 dB 114 dB level SPL");
        m_commands->add(calibrate);
        m_commands->add({"measure.setup", tr("Setup assistant…"), measure, {}, {}, [this]() {
                             m_setup->start(false);
                         }});
    }

    // Signal
    {
        Command toggle{"signal.toggle", tr("Play / Stop"), signal, signalGroup, {"G"}, [this]() {
                           m_generator->toggle();
                       }};
        toggle.sheetText = tr("Play / stop the test signal");
        toggle.checked = [this]() {
            return m_generator->playing();
        };
        m_commands->add(toggle);
        const auto names = m_generator->typeNames();
        for (int type = 0; type < names.size(); ++type) {
            Command item{QStringLiteral("signal.type.%1").arg(type), names.at(type), signal, {}, {}, [this, type]() {
                             m_generator->setType(type);
                         }};
            item.checked = [this, type]() {
                return m_generator->type() == type;
            };
            item.keywords = tr("test signal");
            m_commands->add(item);
        }
        m_commands->add({"signal.settings", tr("Signal settings…"), signal, {}, {}, ui("signal.settings")});
    }

    // View
    {
        const auto layouts = m_layout->layoutNames();
        for (int layout = 0; layout < layouts.size(); ++layout) {
            Command item{QStringLiteral("view.layout.%1").arg(layout), layouts.at(layout), view,
                         layout == 0 ? plotsGroup : QString{}, {QStringLiteral("Ctrl+%1").arg(layout + 1)},
                         [this, layout]() {
                             m_layout->setLayout(layout);
                         }};
            item.checked = [this, layout]() {
                return m_layout->layout() == layout;
            };
            item.keywords = tr("layout");
            item.submenu = tr("Layouts");
            if (layout == 0) {
                item.sheetText = tr("Layouts");
                item.sheetKeys = {"Ctrl+1", QString(QChar(0x2026)), QStringLiteral("Ctrl+%1").arg(layouts.size())};
            }
            m_commands->add(item);
        }
        m_commands->add({"view.saveLayout", tr("Save layout as preset…"), view, {}, {}, ui("view.saveLayout")});
        // §13: palette only, and the presets' own menus
        Command saveIo{"presets.saveIo", tr("Save I/O preset…"), {}, {}, {}, ui("presets.saveIo")};
        saveIo.enabled = [this]() {
            return m_traces->liveCount() > 0;
        };
        saveIo.reason = []() {
            return tr("Add a measurement first.");
        };
        saveIo.keywords = tr("preset interface inputs");
        m_commands->add(saveIo);
        Command saveAnalysis{"presets.saveAnalysis", tr("Save analysis preset…"), {}, {}, {},
                             ui("presets.saveAnalysis")};
        saveAnalysis.enabled = [this]() {
            return m_presetsViewModel->hasMeasurement();
        };
        saveAnalysis.reason = []() {
            return tr("Select a live measurement first.");
        };
        saveAnalysis.keywords = tr("preset resolution window averaging");
        m_commands->add(saveAnalysis);
        Command manage{"presets.manage", tr("Manage presets…"), {}, {}, {}, ui("presets.manage")};
        manage.keywords = tr("preset rename delete import export");
        m_commands->add(manage);
        Command hidden{"view.showHidden", tr("Show hidden traces"), view, {}, {"Shift+H"}, [this]() {
                           m_traces->setShowHidden(!m_traces->showHidden());
                       }};
        hidden.checked = [this]() {
            return m_traces->showHidden();
        };
        m_commands->add(hidden);
        // The window decides: below the D1 widths a toggle opens the panel
        // as an overlay and leaves the docked setting alone (D54).
        Command panel{"view.tracesPanel", tr("Traces panel"), view, appGroup, {"Ctrl+Alt+1"},
                      ui("view.tracesPanel")};
        panel.checked = [this]() {
            return m_tracesPanel;
        };
        panel.sheetText = tr("Show/hide Traces panel / Inspector");
        panel.sheetKeys = {"Ctrl+Alt+1", "Ctrl+Alt+2"};
        m_commands->add(panel);
        Command inspector{"view.inspector", tr("Inspector"), view, {}, {"Ctrl+Alt+2"}, ui("view.inspector")};
        inspector.checked = [this]() {
            return m_inspector;
        };
        m_commands->add(inspector);
        Command resetView{"view.resetView", tr("Reset view"), view, plotsGroup, {"Ctrl+0"}, ui("view.resetView")};
        resetView.sheetText = tr("Reset every plot's view");
        m_commands->add(resetView);
        const QStringList themes{tr("Dark theme"), tr("Light theme"), tr("Follow system theme")};
        for (int theme = 0; theme < themes.size(); ++theme) {
            Command item{QStringLiteral("view.theme.%1").arg(theme), themes.at(theme), view, {}, {},
                         [this, theme]() {
                             m_appearance->setTheme(theme);
                         }};
            item.checked = [this, theme]() {
                return m_appearance->theme() == theme;
            };
            item.submenu = tr("Theme");
            item.menuText = QStringList{tr("Dark"), tr("Light"), tr("Follow system")}.at(theme);
            m_commands->add(item);
        }
    }

    // Help
    {
        Command sheet{"help.shortcuts", tr("Keyboard shortcuts"), help, appGroup, {"F1", "?"}, ui("help.shortcuts")};
        sheet.sheetText = tr("Shortcut sheet");
        m_commands->add(sheet);
        Command wavelength{"help.wavelength", tr("Wavelength calculator"), help, {}, {}, ui("help.wavelength")};
        wavelength.keywords = tr("period speed of sound metres feet");
        m_commands->add(wavelength);
        m_commands->add({"help.logFolder", tr("Show log folder"), help, {}, {}, [this]() {
                             QDir().mkpath(m_logFolder);
                             QDesktopServices::openUrl(logFolder());
                         }});
        m_commands->add({"help.about", tr("About %1").arg(appName()), help, {}, {}, ui("help.about")});
    }

    // Keys without a menu item (§12)
    {
        m_commands->add({"app.palette", tr("Command palette"), {}, appGroup, {"Ctrl+K"}, ui("app.palette")});
        Command previous{"traces.previous", tr("Select previous trace"), {}, tracesGroup, {"Up"}, {}};
        previous.sheetText = tr("Select previous / next trace");
        previous.sheetKeys = {"Up", "Down"};
        m_commands->add(previous);
        Command move{"traces.moveUp", tr("Move trace up"), {}, tracesGroup, {"Alt+Up"}, [this]() {
                         m_traces->moveUp(m_traces->currentIndex());
                     }};
        move.enabled = hasCurrent;
        move.reason = selectTrace;
        move.sheetText = tr("Move trace up / down");
        move.sheetKeys = {"Alt+Up", "Alt+Down"};
        m_commands->add(move);
        Command moveDown{"traces.moveDown", tr("Move trace down"), {}, {}, {"Alt+Down"}, [this]() {
                             m_traces->moveDown(m_traces->currentIndex());
                         }};
        moveDown.enabled = hasCurrent;
        moveDown.reason = selectTrace;
        m_commands->add(moveDown);
        Command hide{"traces.hide", tr("Hide or show the selected traces"), {}, tracesGroup, {"H"}, [this]() {
                         const auto rows = m_traces->selectedRows();
                         bool allVisible = true;
                         for (int row : rows) {
                             allVisible = allVisible && m_traces->data(m_traces->index(row),
                                                                       TracesViewModel::VisibleRole).toBool();
                         }
                         for (int row : rows) {
                             m_traces->setVisible(row, !allVisible);
                         }
                     }};
        hide.enabled = [this]() {
            return m_traces->selectionCount() > 0;
        };
        hide.reason = selectTrace;
        hide.sheetText = tr("Hide or show the selected traces / show hidden traces in the list");
        hide.sheetKeys = {"H", "Shift+H"};
        m_commands->add(hide);
        Command crosshair{"plots.crosshair", tr("Move the crosshair"), {}, plotsGroup, {"Left"}};
        crosshair.sheetText = tr("Move the crosshair (Shift: bigger steps)");
        crosshair.sheetKeys = {"Left", "Right"};
        m_commands->add(crosshair);
        Command pin{"plots.pin", tr("Pin / unpin the crosshair"), {}, plotsGroup, {"Return"}, {}};
        pin.sheetKeys = {"Return", "Esc"};
        m_commands->add(pin);
        Command zoom{"plots.zoom", tr("Zoom the frequency axis"), {}, plotsGroup, {"+"}, {}};
        zoom.sheetKeys = {"+", "-"};
        m_commands->add(zoom);
        Command regions{"app.regions", tr("Next / previous window region"), {}, appGroup, {"F6"}, {}};
        regions.sheetKeys = {"F6", "Shift+F6"};
        m_commands->add(regions);
    }

    // the menus' groups (§4)
    m_commands->setSeparatorsBefore({"file.import", "file.quit", "edit.rename", "edit.preferences", "measure.store",
                                     "measure.average", "measure.calibrate", "signal.type.0", "signal.settings",
                                     "view.layout.0", "view.showHidden", "view.resetView", "view.theme.0",
                                     "help.wavelength", "help.about"});

    m_commands->setDynamicProvider([this]() {
        QList<CommandRegistry::Command> list;
        for (int row = 0; row < m_traces->rowCount(); ++row) {
            const auto index = m_traces->index(row);
            const auto uuid = m_traces->data(index, TracesViewModel::UuidRole).toUuid();
            list.append({QStringLiteral("trace.%1").arg(uuid.toString(QUuid::WithoutBraces)),
                         tr("Go to trace: \"%1\" (%2)")
                             .arg(m_traces->data(index, TracesViewModel::NameRole).toString(),
                                  m_traces->data(index, TracesViewModel::KindLabelRole).toString()),
                         {}, {}, {}, [this, uuid]() {
                             if (!m_traces->showHidden()
                                     && !m_traces->data(m_traces->index(m_traces->rowOf(uuid)),
                                                        TracesViewModel::VisibleRole).toBool()) {
                                 m_traces->setShowHidden(true);
                             }
                             m_traces->selectUuid(uuid);
                         }});
        }
        // A damaged preset says so through PresetsViewModel::message.
        for (const auto &name : m_presetsViewModel->ioNames()) {
            list.append({QStringLiteral("preset.io.%1").arg(name), tr("Load I/O preset: %1").arg(name), {}, {}, {},
                         [this, name]() { m_presetsViewModel->loadIo(name); }});
        }
        for (const auto &name : m_presetsViewModel->layoutNames()) {
            list.append({QStringLiteral("preset.layout.%1").arg(name), tr("Load layout preset: %1").arg(name), {},
                         {}, {}, [this, name]() { m_presetsViewModel->loadLayout(name); }});
        }
        if (m_presetsViewModel->hasMeasurement()) {
            for (const auto &name : m_presetsViewModel->analysisNames()) {
                list.append({QStringLiteral("preset.analysis.%1").arg(name), tr("Load analysis preset: %1").arg(name),
                             {}, {}, {}, [this, name]() { m_presetsViewModel->loadAnalysis(name); }});
            }
        }
        return list;
    });
}

void AppViewModel::showNotConnected(const QString &name)
{
    m_banners->show(QStringLiteral("device"), tr("%1 is not connected. Connect it, or pick another interface.").arg(name),
                    BannerViewModel::Warning, {tr("Choose interface…")}, [this](int) {
                        m_setup->start(false);
                    });
}

// §3: an input interface leaving while it measures stops measuring (the
// global Stop) and says so, by the name it had. Reconnect starts again once
// it is back; until then it says it is not connected.
void AppViewModel::checkDevices()
{
    QStringList lost;
    if (m_traces->measuring()) {
        for (const auto &id : m_traces->liveDevices()) {
            if (m_inputs->indexOf(id) < 0) {
                lost << id;
            }
        }
    }
    for (int row = 0; row < m_inputs->rowCount(); ++row) {
        const QString id = m_inputs->idAt(row);
        m_deviceNames.insert(id, m_inputs->nameOf(id));
    }
    if (!lost.isEmpty()) {
        m_traces->stopAll();
        showDisconnected(lost.first());
    }
}

void AppViewModel::showDisconnected(const QString &deviceId)
{
    const QString name = m_deviceNames.value(deviceId, deviceId);
    m_banners->show(QStringLiteral("device"), tr("%1 was disconnected. Measuring has stopped.").arg(name),
                    BannerViewModel::Error, {tr("Reconnect"), tr("Choose interface…")},
                    [this, deviceId, name](int action) {
                        if (action == 1) {
                            m_setup->start(false);
                        } else if (m_inputs->indexOf(deviceId) >= 0) {
                            m_traces->startAll();
                        } else {
                            showNotConnected(name);
                        }
                    });
}

// Shown while an SPL panel is on screen for a measurement that is not
// calibrated; once dismissed, not again until that changes.
void AppViewModel::updateSplBanner()
{
    const bool wanted = m_layout->plotTypes().contains(LayoutViewModel::SplPanel) && m_spl->hasSource()
                        && !m_spl->calibrated();
    if (wanted == m_splBannerWanted) {
        return;
    }
    m_splBannerWanted = wanted;
    if (wanted) {
        m_banners->show(QStringLiteral("spl"), tr("Levels are in dBFS because this measurement isn't calibrated."),
                        BannerViewModel::Info, {tr("Calibrate SPL…")}, [this](int) {
                            emit uiAction(QStringLiteral("measure.calibrate"));
                        });
    } else {
        m_banners->hide(QStringLiteral("spl"));
    }
}

void AppViewModel::connectRefresh()
{
    auto refresh = [this]() {
        m_commands->refresh();
    };
    connect(m_traces, &TracesViewModel::countChanged, this, refresh);
    connect(m_traces, &TracesViewModel::selectionChanged, this, refresh);
    connect(m_traces, &TracesViewModel::measuringChanged, this, refresh);
    connect(m_traces, &TracesViewModel::showHiddenChanged, this, refresh);
    connect(m_traces, &TracesViewModel::visibilityChanged, this, refresh);
    connect(m_generator, &GeneratorViewModel::playingChanged, this, refresh);
    connect(m_generator, &GeneratorViewModel::typeChanged, this, refresh);
    connect(m_layout, &LayoutViewModel::layoutChanged, this, refresh);
    connect(m_appearance, &AppearanceViewModel::themeChanged, this, refresh);
    connect(m_inputs, &DeviceListViewModel::countChanged, this, refresh);
    connect(m_undo, &UndoViewModel::changed, this, refresh);
    connect(m_compare, &CompareViewModel::changed, this, refresh);
    connect(m_spl, &SplViewModel::sourceChanged, this, refresh);
}
