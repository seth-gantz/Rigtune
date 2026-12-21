// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_SESSIONFILE_H
#define APP_SESSIONFILE_H

#include <QJsonObject>
#include <QString>

#include "persistence/osmfile.h"

// The app's own session format (ARCHITECTURE.md §6):
//
//   { "format": "<APP_ID>.session", "version": 1,
//     "engine": <the .osm session object, unchanged>,
//     "app": { interface state; readers ignore unknown keys } }
//
// The extension is a placeholder until the name is chosen (PLAN open
// question 2).
namespace SessionFile {

constexpr int VERSION = 1;
QString formatId();
QString extension();   // without the dot

struct Content {
    QJsonObject engine;
    QJsonObject app;
    // None for this app's own files; otherwise an OSM 1.5 file, whose
    // root object is `engine` and which has no `app`
    OsmFile::Shape osm = OsmFile::Shape::None;
};

// Writes through a temporary file, so a crash never leaves half a file.
bool write(const QString &path, const Content &content, QString *error = nullptr);

// Reads a file this app wrote, or an OSM 1.5 file of any shape. Fails with
// a plain-language error for a file that is neither, or one from a newer
// version.
bool read(const QString &path, Content &content, QString *error = nullptr);

} // namespace SessionFile

#endif // APP_SESSIONFILE_H
