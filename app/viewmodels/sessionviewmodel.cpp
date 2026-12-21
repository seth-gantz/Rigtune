// SPDX-License-Identifier: GPL-3.0-or-later
#include "sessionviewmodel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QLocale>
#include <QStandardPaths>

#include "bannerviewmodel.h"
#include "layoutviewmodel.h"
#include "persistence/settings.h"
#include "source/measurement.h"
#include "source/sourcelist.h"
#include "tracesviewmodel.h"

SessionViewModel::SessionViewModel(std::shared_ptr<SourceList> sources, TracesViewModel &traces,
                                   LayoutViewModel &layout, BannerViewModel &banners, Settings &settings,
                                   const QString &dataFolder, QObject *parent)
    : QObject(parent),
      m_sources(std::move(sources)),
      m_traces(traces),
      m_layout(layout),
      m_banners(banners),
      m_settings(settings),
      m_folder(dataFolder.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) : dataFolder)
{
    QDir().mkpath(m_folder);

    // Only flags here: `edited` can come while the source list holds its
    // lock, and saving takes it.
    auto edited = [this]() {
        if (!m_loading) {
            setModified(true);
            m_autosaveDue = true;
        }
    };
    connect(&m_traces, &TracesViewModel::edited, this, edited);
    connect(&m_layout, &LayoutViewModel::layoutChanged, this, edited);
    connect(&m_layout, &LayoutViewModel::smoothingChanged, this, edited);

    m_autosave.setInterval(AUTOSAVE_INTERVAL);
    connect(&m_autosave, &QTimer::timeout, this, [this]() {
        if (m_autosaveDue && m_settings.autosave()) {
            autosaveNow();
        }
    });
}

SessionViewModel::~SessionViewModel() = default;

QString SessionViewModel::title() const
{
    if (!m_file.isEmpty()) {
        return QFileInfo(m_file.toLocalFile()).completeBaseName();
    }
    return m_suggested.isEmpty() ? tr("Untitled") : QFileInfo(m_suggested).completeBaseName();
}

QUrl SessionViewModel::fileUrl() const
{
    return m_file;
}

bool SessionViewModel::modified() const
{
    return m_modified;
}

void SessionViewModel::setModified(bool modified)
{
    if (m_modified != modified) {
        m_modified = modified;
        emit modifiedChanged();
    }
}

bool SessionViewModel::autosave() const
{
    return m_settings.autosave();
}

void SessionViewModel::setAutosave(bool on)
{
    if (on != m_settings.autosave()) {
        m_settings.setAutosave(on);
        emit preferencesChanged();
    }
}

bool SessionViewModel::restoreLastSession() const
{
    return m_settings.restoreLastSession();
}

void SessionViewModel::setRestoreLastSession(bool on)
{
    if (on != m_settings.restoreLastSession()) {
        m_settings.setRestoreLastSession(on);
        emit preferencesChanged();
    }
}

QStringList SessionViewModel::recentFiles() const
{
    return m_settings.recentFiles();
}

QStringList SessionViewModel::nameFilters() const
{
    return {tr("Session files (*.%1)").arg(SessionFile::extension())};
}

QStringList SessionViewModel::openNameFilters() const
{
    // §15: one filter for both formats
    return {tr("Session files (*.osm *.%1)").arg(SessionFile::extension())};
}

QStringList SessionViewModel::osmNameFilters() const
{
    // D15: naming the file format
    return {tr("OSM 1.5 session files (*.osm)")};
}

QUrl SessionViewModel::suggestedFile() const
{
    if (!m_file.isEmpty()) {
        return m_file;
    }
    return m_suggested.isEmpty() ? QUrl() : QUrl::fromLocalFile(m_suggested);
}

QString SessionViewModel::defaultSuffix() const
{
    return SessionFile::extension();
}

bool SessionViewModel::recoveryAvailable() const
{
    return m_recovery;
}

QString SessionViewModel::recoveryTime() const
{
    return m_recovery ? QLocale().toString(m_recoveryTime.time(), QLocale::ShortFormat) : QString{};
}

QString SessionViewModel::dataFolder() const
{
    return m_folder;
}

bool SessionViewModel::startUp()
{
    const bool crashed = QFile::exists(markerPath());
    if (crashed && QFile::exists(autosavePath())) {
        // §3: the dialog asks; the marker stays until it is answered.
        m_recovery = true;
        m_recoveryTime = QFileInfo(autosavePath()).lastModified();
        emit recoveryChanged();
        return false;
    }
    writeMarker();
    m_autosave.start();
    if (!m_settings.restoreLastSession() || !QFile::exists(lastPath())) {
        return false;
    }
    QString message;
    if (!readInto(lastPath(), &message)) {
        return false;
    }
    setFile({});   // the last session is not a file the user chose
    return true;
}

void SessionViewModel::shutDown()
{
    m_autosave.stop();
    if (m_recovery) {
        // Quit before the recovery dialog was answered: keep the autosave
        // and the marker, so the next start asks again.
        return;
    }
    const auto content = this->content();
    if (!m_traces.rowCount()) {
        QFile::remove(lastPath());
    } else {
        SessionFile::write(lastPath(), content);
    }
    QFile::remove(autosavePath());
    QFile::remove(markerPath());
}

bool SessionViewModel::save()
{
    if (m_file.isEmpty()) {
        return false;
    }
    return saveAs(m_file);
}

bool SessionViewModel::saveAs(const QUrl &file)
{
    QString message;
    auto path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    const QFileInfo info(path);
    if (info.suffix().isEmpty()) {
        path += QLatin1Char('.') + SessionFile::extension();
    } else if (info.suffix().compare(QLatin1String("osm"), Qt::CaseInsensitive) == 0) {
        // D67: Save writes this app's format, never over an OSM file
        path = info.dir().filePath(info.completeBaseName() + QLatin1Char('.') + SessionFile::extension());
    }
    if (!SessionFile::write(path, content(), &message)) {
        emit error(message);
        return false;
    }
    setFile(QUrl::fromLocalFile(path));
    m_settings.addRecentFile(path);
    emit recentFilesChanged();
    setModified(false);
    return true;
}

bool SessionViewModel::open(const QUrl &file)
{
    const auto path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    const QFileInfo info(path);
    SessionFile::Content content;
    QString message;
    if (!SessionFile::read(path, content, &message)) {
        emit error(message);
        return false;
    }
    switch (content.osm) {
    case OsmFile::Shape::Snapshot:
    case OsmFile::Shape::Equalizer:
        // D67: as in OSM, the trace joins the session
        if (m_traces.addFromFile(content.engine) < 0) {
            emit error(tr("%1 isn't a session file, or it is damaged.").arg(info.fileName()));
            return false;
        }
        break;
    case OsmFile::Shape::Session:
        if (!load(content)) {
            emit error(tr("Some traces in this file could not be opened."));
            return false;
        }
        // Save asks where, in this app's format (§15)
        setFile({}, info.dir().filePath(info.completeBaseName() + QLatin1Char('.') + SessionFile::extension()));
        m_banners.show(QStringLiteral("osm"),
                       tr("Opened an Open Sound Meter 1.5 file. Saving will use the %1 format; use File ▸ Export ▸ "
                          "Session as OSM 1.5 file to keep it compatible.")
                           .arg(QStringLiteral(APP_NAME)));
        // An OSM file names a measurement's interface only by its name;
        // the engine keeps its default when the name isn't found.
        for (const auto &item : OsmFile::flatten(content.engine, nullptr).value("list").toArray()) {
            const auto data = item.toObject().value("data").toObject();
            const auto wanted = data.value("deviceName").toString();
            const auto source = m_sources->getByUUid(QUuid::fromString(data.value("uuid").toString()));
            const auto *measurement = qobject_cast<const Measurement *>(source.get());
            if (measurement && !wanted.isEmpty() && measurement->deviceName() != wanted) {
                emit interfaceMissing(wanted);
                break;
            }
        }
        break;
    case OsmFile::Shape::None:
        if (!load(content)) {
            emit error(tr("Some traces in this file could not be opened."));
            return false;
        }
        setFile(QUrl::fromLocalFile(path));
        break;
    }
    m_settings.addRecentFile(path);
    emit recentFilesChanged();
    return true;
}

bool SessionViewModel::exportOsm(const QUrl &file)
{
    auto path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    if (QFileInfo(path).suffix().isEmpty()) {
        path += QStringLiteral(".osm");
    }
    QString message;
    if (!OsmFile::write(path, engineJson(), &message)) {
        emit error(message);
        return false;
    }
    return true;
}

void SessionViewModel::newSession()
{
    m_loading = true;
    m_traces.clear();
    m_loading = false;
    setFile({});
    setModified(false);
    m_autosaveDue = false;
    QFile::remove(autosavePath());
}

void SessionViewModel::clearRecentFiles()
{
    m_settings.clearRecentFiles();
    emit recentFilesChanged();
}

void SessionViewModel::restoreRecovery()
{
    if (!m_recovery) {
        return;
    }
    QString message;
    const bool ok = readInto(autosavePath(), &message);
    m_recovery = false;
    emit recoveryChanged();
    writeMarker();
    m_autosave.start();
    if (!ok) {
        emit error(message);
        return;
    }
    // Recovered work is not saved anywhere yet.
    setModified(true);
    m_autosaveDue = true;
    m_banners.show(QStringLiteral("restored"), tr("Restored the session from %1.").arg(recoveryTime()));
}

void SessionViewModel::discardRecovery()
{
    if (!m_recovery) {
        return;
    }
    QFile::remove(autosavePath());
    m_recovery = false;
    emit recoveryChanged();
    writeMarker();
    m_autosave.start();
}

bool SessionViewModel::autosaveNow()
{
    if (!SessionFile::write(autosavePath(), content())) {
        return false;
    }
    m_autosaveDue = false;
    return true;
}

QJsonObject SessionViewModel::engineJson() const
{
    return OsmFile::regroup(m_sources->toSessionJSON(), m_traces.groups());
}

SessionFile::Content SessionViewModel::content() const
{
    return {
        engineJson(),
        QJsonObject{
            {"traces", m_traces.toJson()},
            {"layout", m_layout.toJson()},
        },
    };
}

bool SessionViewModel::load(const SessionFile::Content &content)
{
    m_loading = true;
    m_banners.hide(QStringLiteral("osm"));
    m_traces.clear();
    // D67: a group's members join the list in its place
    QList<OsmFile::Group> groups;
    const auto engine = OsmFile::flatten(content.engine, &groups);
    m_traces.setGroups(groups);
    const bool ok = m_sources->fromSessionJSON(engine);
    m_traces.fromJson(content.app.value("traces").toObject());
    m_layout.fromJson(content.app.value("layout").toObject());
    // §3: measurements stopped
    m_traces.stopAll();
    m_loading = false;
    setModified(false);
    m_autosaveDue = false;
    emit loaded();
    return ok;
}

QString SessionViewModel::path(const QString &name) const
{
    return QDir(m_folder).filePath(name);
}

QString SessionViewModel::autosavePath() const
{
    return path(QStringLiteral("autosave.") + SessionFile::extension());
}

QString SessionViewModel::lastPath() const
{
    return path(QStringLiteral("last.") + SessionFile::extension());
}

QString SessionViewModel::markerPath() const
{
    return path(QStringLiteral("running"));
}

bool SessionViewModel::readInto(const QString &path, QString *error)
{
    SessionFile::Content content;
    if (!SessionFile::read(path, content, error)) {
        return false;
    }
    if (!load(content)) {
        if (error) {
            *error = tr("Some traces in this file could not be opened.");
        }
        return false;
    }
    return true;
}

void SessionViewModel::setFile(const QUrl &file, const QString &suggested)
{
    if (m_file != file || m_suggested != suggested) {
        m_file = file;
        m_suggested = suggested;
        emit fileChanged();
    }
}

void SessionViewModel::writeMarker()
{
    QFile marker(markerPath());
    if (marker.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        marker.write(QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toUtf8());
    }
}
