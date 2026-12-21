// SPDX-License-Identifier: GPL-3.0-or-later
/**
 *  The Setup assistant through its interface (PLAN.md §3.2): the QML of
 *  app/ui driven by clicks and keys, over the view models, the engine and
 *  the simulated audio interface with its loopback cable. The test cases
 *  are QML (tst_setupflow.qml); this file runs them and gives them
 *  `harness`, which makes a fresh app for each case.
 *
 *  Each app has its own settings file and data folder, so every case is a
 *  first launch, and only the simulated interface's device is picked: the
 *  platform's own devices (ALSA, CoreAudio, WASAPI) are listed too, which
 *  is why the keyboard run chooses the device from the list.
 */
#include <cmath>
#include <memory>
#include <vector>

#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickStyle>
#include <QTemporaryDir>
#include <QVariantMap>
#include <QtQml/qqmlextensionplugin.h>
#include <QtQuickTest>

#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "context/context.h"
#include "monitor/inputmonitor.h"
#include "viewmodels/appviewmodel.h"
#include "viewmodels/setupviewmodel.h"

Q_IMPORT_QML_PLUGIN(App_ChartsPlugin)
Q_IMPORT_QML_PLUGIN(App_ViewModelsPlugin)
Q_IMPORT_QML_PLUGIN(App_UiPlugin)

using audio::SimulatedPlugin;
using audio::SimulatedSignal;

class Harness : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString deviceId READ deviceId CONSTANT)
    // SETUPFLOW_SCREENSHOTS=folder saves the window at each step there
    Q_PROPERTY(QString screenshots READ screenshots CONSTANT)

public:
    QString screenshots() const
    {
        return qEnvironmentVariable("SETUPFLOW_SCREENSHOTS");
    }

    QString deviceId() const
    {
        return SimulatedPlugin::DEVICE_ID;
    }

    // A fresh app with the simulated interface and its loopback: input 0
    // carries what output 1 plays, inputs 1… are `mics`, each a map of
    // name, delay (samples), gain (dB) and noise (RMS / REFERENCE_RMS).
    // The app lives until the test run ends (stop() silences it), so no
    // window outlives the object its bindings read.
    Q_INVOKABLE QObject *createApp(const QVariantList &mics)
    {
        std::vector<SimulatedSignal::Mic> list;
        for (const auto &value : mics) {
            const auto map = value.toMap();
            SimulatedSignal::Mic mic;
            mic.name = map.value("name").toString();
            mic.delay = map.value("delay", 0).toUInt();
            mic.gain = std::pow(10.0, map.value("gain", 0).toDouble() / 20.0);
            if (map.value("silent").toBool()) {
                mic.gain = 0;
            }
            mic.noise = map.value("noise", 0).toDouble();
            list.push_back(mic);
        }

        auto folder = std::make_unique<QTemporaryDir>();
        AppViewModel::Options options;
        options.settingsPath = QDir(folder->path()).filePath(QStringLiteral("settings.ini"));
        options.dataFolder = QDir(folder->path()).filePath(QStringLiteral("data"));
        auto app = std::make_unique<AppViewModel>(options);
        app->context().audio().addPlugin(
            QSharedPointer<SimulatedPlugin>::create(std::move(list), 48000, 1, /*loopback*/ true));
        QQmlEngine::setObjectOwnership(app.get(), QQmlEngine::CppOwnership);
        auto *result = app.get();
        m_apps.push_back(std::move(app));
        m_folders.push_back(std::move(folder));
        return result;
    }

    // Stops the signal, the measurements and the meters, as the app's quit
    // does (app/main.cpp): shutDown() closes Setup, whose Loader deletes
    // the sheet later; run that deletion now, while the window exists.
    Q_INVOKABLE void stop(QObject *object)
    {
        if (auto *app = qobject_cast<AppViewModel *>(object)) {
            app->shutDown();
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        }
    }

    // A file in the run's own folder, for File ▸ Import and the exports
    Q_INVOKABLE QUrl file(const QString &name) const
    {
        return QUrl::fromLocalFile(QDir(m_files.path()).filePath(name));
    }
    Q_INVOKABLE QUrl writeFile(const QString &name, const QString &content) const
    {
        QFile out(file(name).toLocalFile());
        if (!out.open(QIODevice::WriteOnly) || out.write(content.toUtf8()) < 0) {
            return {};
        }
        return file(name);
    }
    // an image file's size in pixels; invalid if it can't be read
    Q_INVOKABLE QSize imageSize(const QUrl &image) const
    {
        return QImageReader(image.toLocalFile()).size();
    }

    // For the log: what the input monitor reads on `channel`, and how far
    // the reading is from the room noise Setup measured.
    Q_INVOKABLE QString levels(QObject *object, int channel)
    {
        auto *app = qobject_cast<AppViewModel *>(object);
        if (!app) {
            return {};
        }
        const auto level = app->context().inputMonitor().level(static_cast<unsigned int>(channel));
        return QStringLiteral("In %1: peak %2 dBFS, slow %3 dBFS, %4 dB above the room noise%5")
            .arg(channel + 1)
            .arg(level.peak, 0, 'f', 2)
            .arg(level.slow, 0, 'f', 2)
            .arg(SetupThresholds::aboveRoomNoise(level.slow, app->setup()->roomNoise()), 0, 'f', 2)
            .arg(level.clipped ? QStringLiteral(", clipped") : QString{});
    }

private:
    // declared first, so destroyed after the apps whose settings they hold
    QTemporaryDir m_files;
    std::vector<std::unique_ptr<QTemporaryDir>> m_folders;
    std::vector<std::unique_ptr<AppViewModel>> m_apps;
};

class Setup : public QObject
{
    Q_OBJECT

public slots:
    void applicationAvailable()
    {
        QQuickStyle::setStyle(QStringLiteral("Fusion"));
    }

    void qmlEngineAvailable(QQmlEngine *engine)
    {
        engine->rootContext()->setContextProperty(QStringLiteral("harness"), &m_harness);
    }

private:
    Harness m_harness;
};

QUICK_TEST_MAIN_WITH_SETUP(tst_setupflow, Setup)

#include "tst_setupflow.moc"
