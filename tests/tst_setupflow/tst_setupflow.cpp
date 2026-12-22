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

#include <QAccessible>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QTemporaryDir>
#include <QVariantMap>
#include <QtQml/qqmlextensionplugin.h>
#include <QtQuickTest>

#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "context/context.h"
#include "monitor/inputmonitor.h"
#include "namedplugin.h"
#include "viewmodels/appviewmodel.h"
#include "viewmodels/setupviewmodel.h"

Q_IMPORT_QML_PLUGIN(App_ChartsPlugin)
Q_IMPORT_QML_PLUGIN(App_ViewModelsPlugin)
Q_IMPORT_QML_PLUGIN(App_UiPlugin)
Q_IMPORT_QML_PLUGIN(App_StylePlugin)

using audio::SimulatedPlugin;
using audio::SimulatedSignal;

class Harness : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString deviceId READ deviceId CONSTANT)
    // SETUPFLOW_SCREENSHOTS=folder saves the window at each step there
    Q_PROPERTY(QString screenshots READ screenshots CONSTANT)
    // SETUPFLOW_SIZE=960x540 opens the window at that size, for the
    // screenshots at the minimum size (DESIGN.md §17.3); 1280x860 otherwise
    Q_PROPERTY(QSize windowSize READ windowSize CONSTANT)

public:
    QString screenshots() const
    {
        return qEnvironmentVariable("SETUPFLOW_SCREENSHOTS");
    }
    QSize windowSize() const
    {
        const auto parts = qEnvironmentVariable("SETUPFLOW_SIZE").split(QLatin1Char('x'));
        const QSize size(parts.value(0).toInt(), parts.value(1).toInt());
        return size.isValid() && !size.isEmpty() ? size : QSize(1280, 860);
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

    // Adds a second backend that lists one interface (tests/common/namedplugin.h)
    Q_INVOKABLE void addBackend(QObject *object, const QString &name, const QString &id)
    {
        auto *app = qobject_cast<AppViewModel *>(object);
        app->context().audio().addPlugin(QSharedPointer<NamedPlugin>::create(name, id));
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

    // DESIGN.md §17.2. On, as a screen reader turns it on: Qt Quick's
    // controls give themselves their role and name only then. While on,
    // the announcements a screen reader would speak are kept, in place of
    // the platform's, for announcements(); "!" marks an interrupting one.
    Q_INVOKABLE void setAccessibilityActive(bool active) const
    {
        if (active) {
            s_announcements.clear();
            s_previousHandler = QAccessible::installUpdateHandler(&record);
        } else {
            QAccessible::installUpdateHandler(s_previousHandler);
            s_previousHandler = nullptr;
        }
        QAccessible::setActive(active);
    }
    Q_INVOKABLE QStringList announcements() const
    {
        return s_announcements;
    }

    // The items shown in `window`, popups included, that a screen reader
    // would find without a role or a name: every item Tab reaches, and
    // every item with a control's role or one a screen reader reads. Each
    // as "role Class 'objectName' in parent > ... ('text')", for the log.
    Q_INVOKABLE QStringList unnamedControls(QObject *object) const
    {
        QStringList found;
        if (auto *window = qobject_cast<QQuickWindow *>(object)) {
            walk(window->contentItem(), found);
        }
        return found;
    }

    // The first item shown in `window` whose accessible name is `name`:
    // the test reaches controls as a screen reader's user does.
    Q_INVOKABLE QQuickItem *accessibleItem(QObject *object, const QString &name) const
    {
        auto *window = qobject_cast<QQuickWindow *>(object);
        return window ? named(window->contentItem(), name) : nullptr;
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
    static void record(QAccessibleEvent *event)
    {
        if (event->type() == QAccessible::Announcement) {
            const auto *announcement = static_cast<QAccessibleAnnouncementEvent *>(event);
            const bool urgent = announcement->politeness() == QAccessible::AnnouncementPoliteness::Assertive;
            s_announcements << (urgent ? QStringLiteral("!") : QString()) + announcement->message();
        }
    }
    static inline QStringList s_announcements;
    static inline QAccessible::UpdateHandler s_previousHandler = nullptr;

    static bool control(QAccessible::Role role)
    {
        switch (role) {
        case QAccessible::Button:
        case QAccessible::CheckBox:
        case QAccessible::RadioButton:
        case QAccessible::ComboBox:
        case QAccessible::EditableText:
        case QAccessible::Slider:
        case QAccessible::SpinBox:
        case QAccessible::Dial:
        case QAccessible::MenuItem:
        case QAccessible::PageTab:
        case QAccessible::ButtonMenu:
        case QAccessible::ButtonDropDown:
        case QAccessible::Link:
        case QAccessible::ListItem:
        // what a screen reader reads rather than operates (§17.2): meters,
        // plots, tables, banners, dialogs and lists need names too
        case QAccessible::ProgressBar:
        case QAccessible::Chart:
        case QAccessible::Table:
        case QAccessible::AlertMessage:
        case QAccessible::Dialog:
        case QAccessible::List:
            return true;
        default:
            return false;
        }
    }

    static QString describe(QQuickItem *item, QAccessibleInterface *accessible)
    {
        QStringList path;
        for (auto *parent = item->parentItem(); parent && path.size() < 3; parent = parent->parentItem()) {
            if (!parent->objectName().isEmpty()) {
                path << parent->objectName();
            }
        }
        const auto role = accessible ? QString::fromLatin1(QMetaEnum::fromType<QAccessible::Role>().valueToKey(
                                           accessible->role()))
                                     : QStringLiteral("NoInterface");
        const auto text = item->property("text").toString();
        return QStringLiteral("%1 %2 '%3' in %4%5")
            .arg(role, QString::fromLatin1(item->metaObject()->className()), item->objectName(),
                 path.isEmpty() ? QStringLiteral("?") : path.join(QStringLiteral(" > ")),
                 text.isEmpty() ? QString{} : QStringLiteral(" ('%1')").arg(text));
    }

    static QQuickItem *named(QQuickItem *item, const QString &name)
    {
        if (!item->isVisible() || item->opacity() <= 0) {
            return nullptr;
        }
        if (auto *accessible = QAccessible::queryAccessibleInterface(item);
            accessible && item->width() > 0 && accessible->text(QAccessible::Name) == name) {
            return item;
        }
        for (auto *child : item->childItems()) {
            if (auto *found = named(child, name)) {
                return found;
            }
        }
        return nullptr;
    }

    // A combo box or spin box is one control to a screen reader, its
    // editor a part of it; Qt names one by its value when nothing else
    // names it ("Pink noise, combo box"), which says what it holds, not
    // what it is.
    static void walk(QQuickItem *item, QStringList &found)
    {
        if (!item->isVisible() || item->opacity() <= 0) {
            return;
        }
        auto *accessible = QAccessible::queryAccessibleInterface(item);
        const auto role = accessible ? accessible->role() : QAccessible::NoRole;
        const bool whole = role == QAccessible::ComboBox || role == QAccessible::SpinBox;
        if (item->width() > 0 && item->height() > 0 && (item->activeFocusOnTab() || control(role))) {
            const bool roleless = role == QAccessible::NoRole || role == QAccessible::Client;
            const auto name = roleless ? QString{} : accessible->text(QAccessible::Name).trimmed();
            if (name.isEmpty()) {
                found << describe(item, accessible);
            } else if (whole && name == item->property("displayText").toString().trimmed()) {
                found << describe(item, accessible) + QStringLiteral(", named by its value");
            }
        }
        if (whole) {
            return;
        }
        for (auto *child : item->childItems()) {
            walk(child, found);
        }
    }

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
        QQuickStyle::setStyle(QStringLiteral("App.Style"));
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
