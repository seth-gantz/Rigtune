// SPDX-License-Identifier: GPL-3.0-or-later
#include "persistence/osmfile.h"

#include <algorithm>
#include <cmath>

#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMetaEnum>
#include <QSaveFile>
#include <QStringList>

#include "math/bessellpf.h"
#include "math/windowfunction.h"
#include "meta/metafilter.h"
#include "meta/metameasurement.h"
#include "meta/metawindowing.h"
#include "source/standardline.h"
#include "source/union.h"

namespace OsmFile {

namespace {

const QString TYPE = QStringLiteral("type");
const QString DATA = QStringLiteral("data");
const QString LIST = QStringLiteral("list");
const QString UUID = QStringLiteral("uuid");
const QString GROUP = QStringLiteral("Group");

QUuid uuidOf(const QJsonValue &item)
{
    return QUuid::fromString(item.toObject().value(DATA).toObject().value(UUID).toString());
}

// A member without a UUID would get a new one from the engine, and its
// group could not find it again on saving: it gets one here instead.
QJsonValue withUuid(const QJsonValue &item)
{
    if (!uuidOf(item).isNull()) {
        return item;
    }
    auto object = item.toObject();
    auto data = object.value(DATA).toObject();
    data[UUID] = QUuid::createUuid().toString();
    object[DATA] = data;
    return object;
}

void flattenInto(const QJsonArray &list, const QUuid &parent, QJsonArray &out, QList<Group> *groups)
{
    for (const auto &value : list) {
        const auto item = value.toObject();
        if (item.value(TYPE).toString() != GROUP) {
            out.append(parent.isNull() ? value : withUuid(value));
            continue;
        }
        auto data = item.value(DATA).toObject();
        QJsonArray members;
        for (const auto &member : data.value(LIST).toArray()) {
            members.append(withUuid(member));
        }
        data.remove(LIST);

        Group group;
        group.uuid = QUuid::fromString(data.value(UUID).toString());
        if (group.uuid.isNull()) {
            group.uuid = QUuid::createUuid();
            data[UUID] = group.uuid.toString();
        }
        group.parent = parent;
        group.data = data;
        for (const auto &member : members) {
            group.members << uuidOf(member);
        }
        if (groups) {
            groups->append(group);
        }
        flattenInto(members, group.uuid, out, groups);
    }
}

// OSM 1.5's delay field (MeasurementProperties.qml) goes from -96000 to
// 96000 samples. The engine writes that many zeros into its buffers.
constexpr double MAX_DELAY = 96000;
// Every item reads a sample rate and sizes buffers from it: 768 kHz is the
// highest rate current audio interfaces offer.
constexpr double MAX_SAMPLE_RATE = 768000;
// OSM 1.5's Union count list (UnionProperties.qml) offers 2 to 10 sources;
// the engine resizes its source list to the count it reads.
constexpr double MIN_UNION_COUNT = 2;
constexpr double MAX_UNION_COUNT = 10;
// Meta::Filter::getAvailableOrders() offers at most 1 to 10; the engine
// builds the filter's sections from the order it reads.
constexpr double MIN_FILTER_ORDER = 1;
constexpr double MAX_FILTER_ORDER = 10;

bool within(const QJsonValue &value, double min, double max)
{
    return !value.isDouble() || (value.toDouble() >= min && value.toDouble() <= max);
}

// The engine reads each row's first `size` values without checking the row.
bool rowsHold(const QJsonValue &rows, qsizetype size)
{
    const auto list = rows.toArray();
    return std::all_of(list.cbegin(), list.cend(), [size](const QJsonValue &row) {
        return row.isArray() && row.toArray().size() >= size;
    });
}

QMetaEnum enumOf(const QMetaObject &object, const char *name)
{
    return object.enumerator(object.indexOfEnumerator(name));
}

struct EnumKey {
    const char *type;
    const char *key;
    QMetaEnum values;
};

const std::vector<EnumKey> &enumKeys()
{
    static const std::vector<EnumKey> keys{
        {"Measurement", "mode", QMetaEnum::fromType<Meta::Measurement::Mode>()},
        {"Measurement", "averageType", QMetaEnum::fromType<Meta::Measurement::AverageType>()},
        {"Measurement", "filtersFrequency", QMetaEnum::fromType<Filter::Frequency>()},
        {"Measurement", "window.type", QMetaEnum::fromType<WindowFunction::Type>()},
        {"Measurement", "inputFilters", QMetaEnum::fromType<Meta::Measurement::InputFilter>()},
        {"Union", "operation", enumOf(Union::staticMetaObject, "Operation")},
        {"Union", "type", enumOf(Union::staticMetaObject, "Type")},
        {"Filter", "mode", QMetaEnum::fromType<Meta::Measurement::Mode>()},
        {"Filter", "type", QMetaEnum::fromType<Meta::Filter::Type>()},
        {"Windowing", "mode", QMetaEnum::fromType<Meta::Windowing::Mode>()},
        {"Windowing", "domain", QMetaEnum::fromType<Meta::Windowing::SourceDomain>()},
        {"Windowing", "windowFunctionType", QMetaEnum::fromType<WindowFunction::Type>()},
        {"StandardLine", "mode", QMetaEnum::fromType<StandardLine::Mode>()},
        {"Equalizer", "mode", QMetaEnum::fromType<Meta::Measurement::Mode>()},
    };
    return keys;
}

// The engine reads these with toInt() or toVariant(), which pass any
// number on; a value that isn't a number leaves its default.
bool isEnumValue(const QMetaEnum &values, const QJsonValue &value)
{
    if (!value.isDouble()) {
        return true;
    }
    const double number = value.toDouble();
    return number == std::floor(number) && std::fabs(number) < 1e9
           && values.valueToKey(static_cast<int>(number)) != nullptr;
}

QString checkItem(const QString &type, const QJsonObject &data, const QString &where)
{
    for (const auto &rule : enumKeys()) {
        if (type == QLatin1String(rule.type) && !isEnumValue(rule.values, data.value(QLatin1String(rule.key)))) {
            return QStringLiteral("%1.%2 is not a value of %3").arg(where, QLatin1String(rule.key), QLatin1String(rule.values.name()));
        }
    }
    if (!within(data.value(QStringLiteral("sampleRate")), 1, MAX_SAMPLE_RATE)) {
        return QStringLiteral("%1.sampleRate is out of range").arg(where);
    }
    if (type == QLatin1String("Measurement")) {
        if (!within(data.value(QStringLiteral("delay")), -MAX_DELAY, MAX_DELAY)) {
            return QStringLiteral("%1.delay is out of range").arg(where);
        }
        if (!rowsHold(data.value(QStringLiteral("calibration")).toObject().value(LIST), 3)) {
            return QStringLiteral("%1.calibration has a short row").arg(where);
        }
    }
    if (type == QLatin1String("Stored") && !rowsHold(data.value(QStringLiteral("impulse")), 2)) {
        return QStringLiteral("%1.impulse has a short row").arg(where);
    }
    if (type == QLatin1String("Union") && !within(data.value(QStringLiteral("count")), MIN_UNION_COUNT, MAX_UNION_COUNT)) {
        return QStringLiteral("%1.count is out of range").arg(where);
    }
    if (type == QLatin1String("Filter") && !within(data.value(QStringLiteral("order")), MIN_FILTER_ORDER, MAX_FILTER_ORDER)) {
        return QStringLiteral("%1.order is out of range").arg(where);
    }
    if (type == QLatin1String("Group") || type == QLatin1String("Equalizer")) {
        const auto list = data.value(LIST).toArray();
        for (qsizetype i = 0; i < list.size(); ++i) {
            const auto item = list.at(i).toObject();
            const auto problem = checkItem(item.value(TYPE).toString(), item.value(DATA).toObject(),
                                           QStringLiteral("%1.list[%2]").arg(where).arg(i));
            if (!problem.isEmpty()) {
                return problem;
            }
        }
    }
    return {};
}

} // namespace

QString check(const QJsonObject &root)
{
    switch (shapeOf(root)) {
    case Shape::Session: {
        const auto list = root.value(LIST).toArray();
        for (qsizetype i = 0; i < list.size(); ++i) {
            const auto item = list.at(i).toObject();
            const auto problem = checkItem(item.value(TYPE).toString(), item.value(DATA).toObject(),
                                           QStringLiteral(".list[%1]").arg(i));
            if (!problem.isEmpty()) {
                return problem;
            }
        }
        return {};
    }
    case Shape::Snapshot:
        return checkItem(QStringLiteral("Stored"), root.value(DATA).toObject(), QStringLiteral(".data"));
    case Shape::Equalizer:
        return checkItem(QStringLiteral("Equalizer"), root.value(DATA).toObject(), QStringLiteral(".data"));
    case Shape::None:
        break;
    }
    return {};
}

QString checkMeasurement(const QJsonObject &data)
{
    return checkItem(QStringLiteral("Measurement"), data, QStringLiteral("preset"));
}

Shape shapeOf(const QJsonObject &root)
{
    const auto type = root.value(TYPE).toString();
    if (type == QLatin1String("sourcelsist")) {
        return Shape::Session;
    }
    if (type == QLatin1String("stored")) {
        return Shape::Snapshot;
    }
    if (type == QLatin1String("Equalizer")) {
        return Shape::Equalizer;
    }
    return Shape::None;
}

QJsonObject flatten(const QJsonObject &session, QList<Group> *groups)
{
    QJsonArray list;
    flattenInto(session.value(LIST).toArray(), {}, list, groups);
    auto result = session;
    result[LIST] = list;
    return result;
}

QJsonObject regroup(const QJsonObject &session, const QList<Group> &groups)
{
    if (groups.isEmpty()) {
        return session;
    }
    struct Entry {
        QUuid uuid;
        QJsonValue item;
    };
    QList<Entry> items;
    for (const auto &value : session.value(LIST).toArray()) {
        items.append({uuidOf(value), value});
    }
    // inner groups first, so that an outer group finds them as members
    for (auto group = groups.crbegin(); group != groups.crend(); ++group) {
        QJsonArray members;
        qsizetype at = -1;
        for (qsizetype i = 0; i < items.size();) {
            if (!items.at(i).uuid.isNull() && group->members.contains(items.at(i).uuid)) {
                if (at < 0) {
                    at = i;
                }
                members.append(items.takeAt(i).item);
            } else {
                ++i;
            }
        }
        auto data = group->data;
        data[LIST] = members;
        Entry entry{group->uuid, QJsonObject{{TYPE, GROUP}, {DATA, data}}};
        if (at < 0) {
            items.append(entry);
        } else {
            items.insert(at, entry);
        }
    }
    QJsonArray list;
    for (const auto &entry : items) {
        list.append(entry.item);
    }
    auto result = session;
    result[LIST] = list;
    return result;
}

QString groupPath(const QList<Group> &groups, const QUuid &item)
{
    QStringList names;
    QUuid current = item;
    // a file can't make a cycle (members are nested JSON), but stop anyway
    for (int depth = 0; depth < groups.size(); ++depth) {
        const auto group = std::find_if(groups.cbegin(), groups.cend(), [&current](const Group &g) {
            return g.members.contains(current);
        });
        if (group == groups.cend()) {
            break;
        }
        names.prepend(group->data.value(QStringLiteral("name")).toString());
        current = group->uuid;
    }
    return names.join(QStringLiteral(" / "));
}

bool write(const QString &path, const QJsonObject &session, QString *error)
{
    auto fail = [&](const QString &reason) {
        if (error) {
            *error = QCoreApplication::translate("OsmFile", "Couldn't write %1: %2").arg(QFileInfo(path).fileName(), reason);
        }
        return false;
    };
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return fail(file.errorString());
    }
    file.write(QJsonDocument(session).toJson(QJsonDocument::Compact));
    if (!file.commit()) {
        return fail(file.errorString());
    }
    return true;
}

} // namespace OsmFile
