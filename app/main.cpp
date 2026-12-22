// SPDX-License-Identifier: GPL-3.0-or-later
//
// The app. It makes the AppViewModel, hands it to the window as its one
// required property, and registers nothing itself: the QML modules
// App.ViewModels, App.Charts and App.Ui hold every type QML sees
// (ARCHITECTURE.md T1).
//
//   app [--settings file.ini] [--data folder] [--simulated]
//       [--size WxH] [--screenshot file.png [--delay ms]] [--startup-time]
//       [--benchmark [--duration s] [--warm-up s] [--check]]
//
// --simulated adds the simulated interface with its loopback (Phase 2), for
// trying the app and for CI. --startup-time prints the time to a ready
// window (PLAN.md §3.3) and quits. --benchmark times the start, then
// measures four transfer functions from the simulated interface in the
// workspace and prints the metrics of PLAN.md §2.4 (§3.3).

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>

#include <QCommandLineParser>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QMutex>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QtQml/qqmlextensionplugin.h>

#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "benchmark.h"
#include "context/context.h"
#include "persistence/settings.h"
#include "source/measurement.h"
#include "viewmodels/appviewmodel.h"
#include "viewmodels/generatorviewmodel.h"
#include "viewmodels/layoutviewmodel.h"
#include "viewmodels/setupviewmodel.h"
#include "viewmodels/tracesviewmodel.h"

Q_IMPORT_QML_PLUGIN(App_ChartsPlugin)
Q_IMPORT_QML_PLUGIN(App_ViewModelsPlugin)
Q_IMPORT_QML_PLUGIN(App_UiPlugin)
Q_IMPORT_QML_PLUGIN(App_StylePlugin)

namespace {

// The log folder (Help ▸ Show log folder): this run's messages, and the
// previous run's in a second file.
QFile *logFile = nullptr;
QMutex logMutex;
QtMessageHandler defaultHandler = nullptr;

void writeLog(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    {
        QMutexLocker lock(&logMutex);
        if (logFile && logFile->isOpen()) {
            static const char *const names[] = {"debug", "warning", "critical", "fatal", "info"};
            QTextStream out(logFile);
            out << QDateTime::currentDateTime().toString(Qt::ISODateWithMs) << ' '
                << names[std::min<int>(type, 4)] << ' ' << message << '\n';
            out.flush();
        }
    }
    if (defaultHandler) {
        defaultHandler(type, context, message);
    }
}

void openLog(const QString &folder)
{
    QDir().mkpath(folder);
    const QString path = QDir(folder).filePath(QStringLiteral(APP_ID ".log"));
    const QString previous = path + QStringLiteral(".1");
    QFile::remove(previous);
    QFile::rename(path, previous);
    static QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        logFile = &file;
    }
    defaultHandler = qInstallMessageHandler(writeLog);
}

// --benchmark's scenario (PLAN.md §3.3): what Setup would leave, for each of
// the simulated interface's four mics, in the Transfer function layout with
// the Traces panel and the Inspector open and pink noise playing.
Benchmark::Scenario workspaceScenario(AppViewModel &app, const audio::SimulatedPlugin &simulated)
{
    auto transforms = std::make_shared<std::atomic<quint64>>(0);
    Benchmark::Scenario scenario;
    scenario.name = QStringLiteral("app workspace: Transfer function layout, Traces panel and Inspector open, "
                                   "%1 transfer functions, FFT 16384, 48 kHz, pink noise playing")
                        .arg(simulated.mics().size());
    scenario.measurements = static_cast<int>(simulated.mics().size());
    scenario.requestFrames = true;
    scenario.transforms = [transforms]() {
        return transforms->load();
    };
    scenario.stalls = [&simulated]() {
        return simulated.stalls();
    };
    scenario.start = [&app, &simulated, transforms]() {
        app.setup()->close();
        const auto &mics = simulated.mics();
        for (unsigned int i = 0; i < mics.size(); ++i) {
            MeasurementConfig config;
            config.name = mics[i].name;
            config.deviceId = QString::fromLatin1(audio::SimulatedPlugin::DEVICE_ID);
            config.micChannel = i + 1;
            config.referenceChannel = 0;   // the loopback
            config.delay = static_cast<int>(mics[i].delay);
            const int row = app.traces()->addMeasurement(config);
            QObject::connect(app.traces()->measurement(row), &Abstract::Source::readyRead, &app, [transforms]() {
                ++*transforms;
            }, Qt::DirectConnection);
        }
        app.layout()->setLayout(0);
        app.setTracesPanelVisible(true);
        app.setInspectorVisible(true);
        app.traces()->select(0);
        // pink noise at -6 dBFS peak reads about -22 dBFS: the level the
        // simulated mics' noise is set against
        app.generator()->setDeviceId(QString::fromLatin1(audio::SimulatedPlugin::DEVICE_ID));
        app.generator()->setOutputChannels({0});
        app.generator()->setLevel(-6);
        app.generator()->play();
        app.traces()->startAll();
    };
    return scenario;
}

} // namespace

int main(int argc, char *argv[])
{
    QElapsedTimer startTimer;
    startTimer.start();

    QCoreApplication::setOrganizationName(QStringLiteral(APP_ID));
    QCoreApplication::setApplicationName(QStringLiteral(APP_ID));
    QGuiApplication::setApplicationDisplayName(QStringLiteral(APP_NAME));
    QCoreApplication::setApplicationVersion(QStringLiteral(APP_VERSION));

    // The interface size (Preferences, D16) is QT_SCALE_FACTOR, which has
    // to be set before the application exists; --settings is read by hand
    // for the same reason.
    QString settingsPath;
    bool benchmark = false;
    for (int i = 1; i < argc; ++i) {
        if (i + 1 < argc && qstrcmp(argv[i], "--settings") == 0) {
            settingsPath = QString::fromLocal8Bit(argv[i + 1]);
        }
        benchmark = benchmark || qstrcmp(argv[i], "--benchmark") == 0;
    }
    // --benchmark without --settings runs at 100 %, whatever the user chose
    if (!benchmark || !settingsPath.isEmpty()) {
        const Settings settings(settingsPath);
        const int scale = settings.interfaceScale();
        if (scale != 100 && qEnvironmentVariableIsEmpty("QT_SCALE_FACTOR")) {
            qputenv("QT_SCALE_FACTOR", QByteArray::number(scale / 100.0));
        }
    }
    // 4x multisampling smooths the trace edges (D31)
    QSurfaceFormat format = QSurfaceFormat::defaultFormat();
    format.setSamples(4);
    QSurfaceFormat::setDefaultFormat(format);

    QGuiApplication application(argc, argv);
    // the window icon (D78); on Wayland the desktop file's name links the
    // window to its icon and name
    QIcon icon;
    for (const int size : {16, 24, 32, 48, 64, 128, 256, 512}) {
        icon.addFile(QStringLiteral(":/app-icon/rigtune-%1.png").arg(size), QSize(size, size));
    }
    QGuiApplication::setWindowIcon(icon);
    QGuiApplication::setDesktopFileName(QStringLiteral(APP_DESKTOP_ID));
    QQuickStyle::setStyle(QStringLiteral("App.Style"));   // Fusion, with 3:1 field outlines (D71)

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral(APP_NAME));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption settingsOption("settings", "Use this settings file (INI).", "file");
    QCommandLineOption dataOption("data", "Keep presets, autosave and logs in this folder.", "folder");
    QCommandLineOption simulatedOption("simulated", "Add the simulated audio interface, with its loopback.");
    QCommandLineOption sizeOption("size", "Window size in logical pixels.", "WxH");
    QCommandLineOption screenshotOption("screenshot", "Save the window to this file and quit.", "file");
    QCommandLineOption delayOption("delay", "Milliseconds before the screenshot.", "ms", "1500");
    QCommandLineOption startupOption("startup-time", "Print the time to a ready window and quit.");
    QCommandLineOption benchmarkOption("benchmark",
                                       "Time the start, measure four transfer functions from the simulated "
                                       "interface in the workspace, print the metrics and quit.");
    QCommandLineOption durationOption("duration", "Benchmark length in seconds.", "s", "60");
    QCommandLineOption warmUpOption("warm-up", "Seconds before the benchmark starts measuring.", "s", "5");
    QCommandLineOption checkOption("check", "Exit with status 2 if the benchmark misses a target.");
    parser.addOptions({settingsOption, dataOption, simulatedOption, sizeOption, screenshotOption, delayOption,
                       startupOption, benchmarkOption, durationOption, warmUpOption, checkOption});
    parser.process(application);

    AppViewModel::Options options;
    options.settingsPath = parser.value(settingsOption);
    options.dataFolder = parser.value(dataOption);
    // --benchmark leaves the user's settings and sessions alone: without
    // --settings and --data it keeps them in a temporary folder, and so
    // starts as a first launch does, with the Setup assistant
    QTemporaryDir benchmarkFolder;
    if (benchmark && options.settingsPath.isEmpty()) {
        options.settingsPath = benchmarkFolder.filePath(QStringLiteral("settings.ini"));
    }
    if (benchmark && options.dataFolder.isEmpty()) {
        options.dataFolder = benchmarkFolder.filePath(QStringLiteral("data"));
    }
    auto app = std::make_unique<AppViewModel>(options);
    openLog(app->logFolder().toLocalFile());
    qInfo().noquote() << APP_NAME << APP_VERSION << "with Qt" << qVersion();
    QSharedPointer<audio::SimulatedPlugin> simulated;
    if (parser.isSet(simulatedOption) || benchmark) {
        simulated = QSharedPointer<audio::SimulatedPlugin>::create(std::vector<audio::SimulatedSignal::Mic>{}, 48000,
                                                                   1, /*loopback*/ true);
        app->context().audio().addPlugin(simulated);
    }

    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"app", QVariant::fromValue<QObject *>(app.get())}});
    engine.loadFromModule("App.Ui", "Main");
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window) {
        return 1;
    }

    // window state (ARCHITECTURE T12), kept by the app's settings service
    // the benchmark's 1440 × 900 docks both panels (D1)
    const auto size = parser.value(sizeOption).isEmpty() && benchmark ? QStringList{"1440", "900"}
                                                                       : parser.value(sizeOption).split('x');
    const QRect geometry = app->settings().windowGeometry();
    if (size.size() == 2) {
        window->resize(size[0].toInt(), size[1].toInt());
    } else if (geometry.isValid()) {
        window->setGeometry(geometry);
        if (app->settings().windowFullScreen()) {
            window->showFullScreen();
        } else if (app->settings().windowMaximized()) {
            window->showMaximized();
        }
    }

    app->startUp();

    // PLAN.md §3.3: from the start of main() to the first frame on screen,
    // which shows the Setup assistant on a first launch.
    const bool startupOnly = parser.isSet(startupOption);
    auto startupMs = std::make_shared<qint64>(-1);
    Benchmark *run = nullptr;
    if (benchmark) {
        run = new Benchmark(window, workspaceScenario(*app, *simulated),
                            std::chrono::seconds(parser.value(durationOption).toInt()),
                            std::chrono::seconds(parser.value(warmUpOption).toInt()), &application);
        const bool check = parser.isSet(checkOption);
        QObject::connect(run, &Benchmark::finished, &application, [check, startupMs](const Benchmark::Result &r) {
            auto result = r;
            result.startupMs = *startupMs;
            std::printf("%s\n\n%s", qPrintable(result.json()), qPrintable(result.table()));
            std::fflush(stdout);
            QCoreApplication::exit(check && !result.meetsTargets() ? 2 : 0);
        });
    }
    // frameSwapped comes from the render thread, queued: a second call can
    // already be waiting when the first disconnects, so `done` guards it
    auto connection = std::make_shared<QMetaObject::Connection>();
    auto done = std::make_shared<bool>(false);
    *connection = QObject::connect(window, &QQuickWindow::frameSwapped, window, [&, connection, done]() {
        QObject::disconnect(*connection);
        if (*done)
            return;
        *done = true;
        const auto ms = startTimer.elapsed();
        *startupMs = ms;
        const char *what = app->setup()->isOpen() ? "Setup assistant" : "workspace";
        qInfo().noquote() << QStringLiteral("Ready: %1 shown %2 ms after start").arg(what).arg(ms);
        if (run) {
            QTimer::singleShot(0, run, &Benchmark::start);
        }
        if (startupOnly) {
            std::printf("{\"ready\": \"%s\", \"ms\": %lld}\n", what, static_cast<long long>(ms));
            std::fflush(stdout);
            QTimer::singleShot(0, &application, &QCoreApplication::quit);
        }
    });

    if (parser.isSet(screenshotOption)) {
        const QString file = parser.value(screenshotOption);
        QTimer::singleShot(parser.value(delayOption).toInt(), &application, [window, file]() {
            const bool saved = window->grabWindow().save(file);
            std::fprintf(stderr, "%s %s\n", saved ? "saved" : "could not save", qPrintable(file));
            QCoreApplication::exit(saved ? 0 : 1);
        });
    }

    QObject::connect(&application, &QCoreApplication::aboutToQuit, app.get(), [&app, window]() {
        // maximized or full screen, the window keeps its normal geometry
        const bool maximized = window->visibility() == QWindow::Maximized;
        const bool fullScreen = window->visibility() == QWindow::FullScreen;
        app->settings().setWindowGeometry(maximized || fullScreen ? app->settings().windowGeometry()
                                                                  : window->geometry(),
                                          maximized, fullScreen);
        app->shutDown();
    });

    const int status = application.exec();
    // shutDown() closes Setup from aboutToQuit, after the event loop has
    // ended, so its Loader's deleteLater() of the sheet would never run and
    // the sheet would outlive the engine (LeakSanitizer reports it): run
    // the deferred deletions now.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    // `engine` is declared after `app`, so the QML goes first, before the
    // view models it points into.
    return status;
}
