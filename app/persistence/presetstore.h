// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_PRESETSTORE_H
#define APP_PRESETSTORE_H

#include <QJsonObject>
#include <QStringList>

// Presets as JSON files in the app's data folder, one folder per kind
// (DESIGN.md §13). Phase 3 saves and reads I/O presets for Setup step ⑤;
// managing them (rename, delete, import, export) and the layout and
// analysis kinds come in Phase 4.
class PresetStore
{
public:
    // `folder` empty: <AppDataLocation>/presets.
    explicit PresetStore(const QString &folder = {});

    QStringList names(const QString &kind) const;        // sorted
    bool contains(const QString &kind, const QString &name) const;
    bool save(const QString &kind, const QString &name, const QJsonObject &preset);
    QJsonObject load(const QString &kind, const QString &name) const;   // empty if missing

    // `base`, or "base (2)", "base (3)"... whichever is free (§6.5).
    QString uniqueName(const QString &kind, const QString &base) const;

    static constexpr const char *IO = "io";

private:
    QString path(const QString &kind, const QString &name) const;

    QString m_folder;
};

#endif // APP_PRESETSTORE_H
