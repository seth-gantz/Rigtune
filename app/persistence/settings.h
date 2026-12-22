// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_SETTINGS_H
#define APP_SETTINGS_H

#include <memory>

#include <QObject>
#include <QRect>
#include <QStringList>
#include <QVariant>

class QSettings;

// The app's settings, with typed accessors (ARCHITECTURE T11). Only the
// app reads and writes them; QML sees view-model properties, never a key.
// The engine never touches settings (ARCHITECTURE §1 rule 4).
class Settings : public QObject
{
    Q_OBJECT

public:
    // `path` empty: the platform's settings store for the app. Otherwise an
    // INI file at that path (tests, and --settings).
    explicit Settings(const QString &path = {}, QObject *parent = nullptr);
    ~Settings() override;

    enum Theme { Dark, Light, System };

    int theme() const;                    // Theme, default Dark (DESIGN.md §9.1)
    void setTheme(int theme);
    int interfaceScale() const;           // percent, 100-200; applied at the next start (D16)
    void setInterfaceScale(int percent);

    bool setupDone() const;               // the Setup assistant ran to the end once
    void setSetupDone(bool done);

    double generatorLevel() const;        // dBFS; -40 until the user picks one (§5.1)
    void setGeneratorLevel(double dBFS);
    int generatorType() const;            // GeneratorViewModel's index
    void setGeneratorType(int type);

    bool autosave() const;                // §16.3, default on
    void setAutosave(bool on);
    bool restoreLastSession() const;      // §16.3, default on
    void setRestoreLastSession(bool on);

    QStringList recentFiles() const;      // newest first, at most RECENT_FILES
    void addRecentFile(const QString &path);
    void clearRecentFiles();
    static constexpr int RECENT_FILES = 10;

    bool metricUnits() const;             // default from the system locale (§16.3)
    void setMetricUnits(bool metric);

    bool inspectorAdvancedOpen() const;   // §5.7
    void setInspectorAdvancedOpen(bool open);

    QRect windowGeometry() const;         // invalid until saved once
    bool windowMaximized() const;
    bool windowFullScreen() const;
    // the normal geometry, kept while maximized or full screen
    void setWindowGeometry(const QRect &geometry, bool maximized, bool fullScreen = false);

    int layout() const;
    void setLayout(int layout);
    int smoothing() const;                // LayoutViewModel's index, default 1/12 octave
    void setSmoothing(int index);

    QString splTiles() const;             // the SPL panel's tiles as JSON (§7); empty: the defaults
    void setSplTiles(const QString &json);

    QStringList recentCommands() const;   // command palette, newest first
    void setRecentCommands(const QStringList &ids);

    QString startupPreset() const;        // I/O preset used at start (§6.5)
    void setStartupPreset(const QString &name);

    void sync();

signals:
    void changed();

private:
    QVariant value(const QString &key, const QVariant &fallback = {}) const;
    void setValue(const QString &key, const QVariant &value);

    std::unique_ptr<QSettings> m_settings;
};

#endif // APP_SETTINGS_H
