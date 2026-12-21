// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_PRESETSTORE_H
#define APP_PRESETSTORE_H

#include <QJsonObject>
#include <QStringList>

// Presets as JSON files in the app's data folder, one folder per kind
// (DESIGN.md §13). Each file holds the preset's name and kind besides its
// values; what the values mean, and checking them, is PresetsViewModel's.
class PresetStore
{
public:
    // `folder` empty: <AppDataLocation>/presets.
    explicit PresetStore(const QString &folder = {});

    QStringList names(const QString &kind) const;        // sorted
    bool contains(const QString &kind, const QString &name) const;
    bool save(const QString &kind, const QString &name, const QJsonObject &preset);
    QJsonObject load(const QString &kind, const QString &name) const;   // empty if missing
    // false if `from` is missing or `to` is taken or empty
    bool rename(const QString &kind, const QString &from, const QString &to);
    bool remove(const QString &kind, const QString &name);

    // A preset file anywhere, for Import: its object, empty unless it is a
    // JSON object with a name and a known kind.
    static QJsonObject readFile(const QString &path);
    static bool writeFile(const QString &path, const QJsonObject &preset);

    // `base`, or "base (2)", "base (3)"... whichever is free (§6.5).
    QString uniqueName(const QString &kind, const QString &base) const;

    static constexpr const char *IO = "io";
    static constexpr const char *LAYOUT = "layout";
    static constexpr const char *ANALYSIS = "analysis";

private:
    QString path(const QString &kind, const QString &name) const;

    QString m_folder;
};

#endif // APP_PRESETSTORE_H
