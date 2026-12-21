// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_OSMFILE_H
#define APP_OSMFILE_H

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QUuid>

// Files from Open Sound Meter 1.5.x (ARCHITECTURE.md §6). The engine reads
// and writes their items; this is what the app adds around it:
//
// * the three shapes a file can have: a session ("sourcelsist", sic), one
//   snapshot ("stored") or one equaliser ("Equalizer");
// * groups. The engine keeps a group's members in a list of its own, which
//   the charts and the Traces panel never see. The app opens a session with
//   its groups taken apart, members in the group's place, and puts them
//   back together when it saves (PARITY.md, D67);
// * writing a session as OSM writes it, for File ▸ Export.
namespace OsmFile {

enum class Shape { None, Session, Snapshot, Equalizer };

// From the root's "type"; None for anything else, the app's own format too.
Shape shapeOf(const QJsonObject &root);

// A group as the file had it, without its members' data.
struct Group {
    QUuid uuid;
    QUuid parent;              // the group it sits in; null at the top
    QJsonObject data;          // its own keys, "list" left out
    QList<QUuid> members;      // direct members in file order, groups too
};

// A session with every group replaced by its members, depth first, and
// the groups it had, outer before inner (if `groups` isn't null).
QJsonObject flatten(const QJsonObject &session, QList<Group> *groups);

// The other way: each group gathers the members still in the list, in
// their order there, at the place of the first; a group whose members are
// all gone goes at the end. Items that belong to no group stay as they are.
QJsonObject regroup(const QJsonObject &session, const QList<Group> &groups);

// Values the engine would load without checking (found by fuzzing the
// loader under UBSan, tst_osmfiles): a number it puts in an enum must be
// one of the enum's values, and a measurement's delay within OSM's own
// limit, ±96 000 samples. Returns an empty string if `root` (a file of any
// shape) is fine, otherwise where it isn't, for the log.
QString check(const QJsonObject &root);
// The same checks for a measurement's settings alone, as analysis presets
// keep them (DESIGN.md §13).
QString checkMeasurement(const QJsonObject &data);

// "Group / Inner group" for an item in a group, or empty.
QString groupPath(const QList<Group> &groups, const QUuid &item);

// Writes `session` (a "sourcelsist" object) compact, as OSM does, through
// a temporary file.
bool write(const QString &path, const QJsonObject &session, QString *error = nullptr);

} // namespace OsmFile

#endif // APP_OSMFILE_H
