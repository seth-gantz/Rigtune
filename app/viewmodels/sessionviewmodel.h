// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_SESSIONVIEWMODEL_H
#define APP_SESSIONVIEWMODEL_H

#include <memory>

#include <QDateTime>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include "persistence/sessionfile.h"

class SourceList;
class TracesViewModel;
class LayoutViewModel;
class BannerViewModel;
class Settings;

// The session (DESIGN.md §3, §15, §16.4): save and open in the app's own
// format, autosave every 30 s with a crash marker, recovery, the last
// session at start, recent files and the unsaved-changes state (T13).
// It also opens OSM 1.5 .osm files of every shape and exports the session
// as one (§15, D67).
//
// The data folder holds:
//   autosave.<ext>  the autosave, every AUTOSAVE_INTERVAL while edited
//   last.<ext>      the session at the last clean quit
//   running         the crash marker: present while the app runs
class SessionViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(QString title READ title NOTIFY fileChanged)
    Q_PROPERTY(QUrl fileUrl READ fileUrl NOTIFY fileChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY modifiedChanged)
    Q_PROPERTY(QStringList recentFiles READ recentFiles NOTIFY recentFilesChanged)
    Q_PROPERTY(QStringList nameFilters READ nameFilters CONSTANT)          // Save
    Q_PROPERTY(QStringList openNameFilters READ openNameFilters CONSTANT)  // Open: also .osm
    Q_PROPERTY(QStringList osmNameFilters READ osmNameFilters CONSTANT)    // Export as OSM 1.5
    // where Save as starts: the file, or after opening an .osm file the
    // same name in this app's format
    Q_PROPERTY(QUrl suggestedFile READ suggestedFile NOTIFY fileChanged)
    Q_PROPERTY(QString defaultSuffix READ defaultSuffix CONSTANT)
    Q_PROPERTY(bool recoveryAvailable READ recoveryAvailable NOTIFY recoveryChanged)
    Q_PROPERTY(QString recoveryTime READ recoveryTime NOTIFY recoveryChanged)
    // Preferences ▸ Session (§16.3)
    Q_PROPERTY(bool autosave READ autosave WRITE setAutosave NOTIFY preferencesChanged)
    Q_PROPERTY(bool restoreLastSession READ restoreLastSession WRITE setRestoreLastSession NOTIFY preferencesChanged)

public:
    static constexpr int AUTOSAVE_INTERVAL = 30000;   // ms, as in OSM (§15)

    SessionViewModel(std::shared_ptr<SourceList> sources, TracesViewModel &traces, LayoutViewModel &layout,
                     BannerViewModel &banners, Settings &settings, const QString &dataFolder = {},
                     QObject *parent = nullptr);
    ~SessionViewModel() override;

    QString title() const;
    QUrl fileUrl() const;
    bool modified() const;
    void setModified(bool modified);
    QStringList recentFiles() const;
    QStringList nameFilters() const;
    QString defaultSuffix() const;
    QStringList openNameFilters() const;
    QStringList osmNameFilters() const;
    QUrl suggestedFile() const;
    bool autosave() const;
    void setAutosave(bool on);
    bool restoreLastSession() const;
    void setRestoreLastSession(bool on);
    bool recoveryAvailable() const;
    QString recoveryTime() const;
    QString dataFolder() const;

    // Start-up (§3): a crash leaves recoveryAvailable for the dialog;
    // otherwise the last session is reopened when the setting is on.
    // Returns true if a session was opened.
    bool startUp();
    // A clean quit: the last session is written and the marker removed.
    void shutDown();

    Q_INVOKABLE bool save();                     // false: ask for a file (saveAs)
    Q_INVOKABLE bool saveAs(const QUrl &file);
    // Opens a session, or adds the trace of a one-snapshot or equaliser
    // .osm file to this one (D67).
    Q_INVOKABLE bool open(const QUrl &file);
    // File ▸ Export ▸ Session as OSM 1.5 file (§15)
    Q_INVOKABLE bool exportOsm(const QUrl &file);
    // a recent file's path as a URL (QML has no QUrl::fromLocalFile)
    Q_INVOKABLE static QUrl urlOf(const QString &path)
    {
        return QUrl::fromLocalFile(path);
    }
    Q_INVOKABLE void newSession();
    Q_INVOKABLE void clearRecentFiles();
    Q_INVOKABLE void restoreRecovery();          // "Restore"
    Q_INVOKABLE void discardRecovery();          // "Start fresh"
    Q_INVOKABLE bool autosaveNow();

    SessionFile::Content content() const;
    // the session as OSM 1.5 saves it, groups put back together
    QJsonObject engineJson() const;
    bool load(const SessionFile::Content &content);

signals:
    void fileChanged();
    void modifiedChanged();
    void recentFilesChanged();
    void recoveryChanged();
    void preferencesChanged();
    void loaded();
    void error(QString text);
    // An OSM file's measurement names an interface that is not connected:
    // it measures with the default one, as in OSM (§3, D67).
    void interfaceMissing(const QString &name);

private:
    QString path(const QString &name) const;
    QString autosavePath() const;
    QString lastPath() const;
    QString markerPath() const;
    bool readInto(const QString &path, QString *error);
    void setFile(const QUrl &file, const QString &suggested = {});
    void writeMarker();

    std::shared_ptr<SourceList> m_sources;
    TracesViewModel &m_traces;
    LayoutViewModel &m_layout;
    BannerViewModel &m_banners;
    Settings &m_settings;
    QString m_folder;
    QUrl m_file;
    QString m_suggested;   // a path in this app's format, while m_file is empty
    QTimer m_autosave;
    QDateTime m_recoveryTime;
    bool m_modified = false;
    bool m_autosaveDue = false;
    bool m_loading = false;
    bool m_recovery = false;
};

#endif // APP_SESSIONVIEWMODEL_H
