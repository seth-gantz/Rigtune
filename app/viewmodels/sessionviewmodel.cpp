// SPDX-License-Identifier: GPL-3.0-or-later
#include "sessionviewmodel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QStandardPaths>

#include "bannerviewmodel.h"
#include "layoutviewmodel.h"
#include "persistence/settings.h"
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
    return m_file.isEmpty() ? tr("Untitled") : QFileInfo(m_file.toLocalFile()).completeBaseName();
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
    // .osm joins in Phase 4 (§15)
    return {tr("Session files (*.%1)").arg(SessionFile::extension())};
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
    if (QFileInfo(path).suffix().isEmpty()) {
        path += QLatin1Char('.') + SessionFile::extension();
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
    QString message;
    if (!readInto(path, &message)) {
        emit error(message);
        return false;
    }
    setFile(QUrl::fromLocalFile(path));
    m_settings.addRecentFile(path);
    emit recentFilesChanged();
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

SessionFile::Content SessionViewModel::content() const
{
    return {
        m_sources->toSessionJSON(),
        QJsonObject{
            {"traces", m_traces.toJson()},
            {"layout", m_layout.toJson()},
        },
    };
}

bool SessionViewModel::load(const SessionFile::Content &content)
{
    m_loading = true;
    m_traces.clear();
    const bool ok = m_sources->fromSessionJSON(content.engine);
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

void SessionViewModel::setFile(const QUrl &file)
{
    if (m_file != file) {
        m_file = file;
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
