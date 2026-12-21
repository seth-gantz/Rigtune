// SPDX-License-Identifier: GPL-3.0-or-later
#include "persistence/presetstore.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

PresetStore::PresetStore(const QString &folder) :
    m_folder(folder.isEmpty()
             ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/presets"
             : folder)
{
}

// The file name is a hash of the preset's name, so any name works on every
// file system; the name itself is stored inside.
QString PresetStore::path(const QString &kind, const QString &name) const
{
    const auto hash = QCryptographicHash::hash(name.toUtf8(), QCryptographicHash::Sha1).toHex().left(16);
    return QString("%1/%2/%3.json").arg(m_folder, kind, QString::fromLatin1(hash));
}

QStringList PresetStore::names(const QString &kind) const
{
    QStringList list;
    QDir dir(m_folder + "/" + kind);
    for (const auto &entry : dir.entryInfoList({"*.json"}, QDir::Files)) {
        QFile file(entry.filePath());
        if (file.open(QIODevice::ReadOnly)) {
            const auto name = QJsonDocument::fromJson(file.readAll()).object()["name"].toString();
            if (!name.isEmpty()) {
                list << name;
            }
        }
    }
    list.sort(Qt::CaseInsensitive);
    return list;
}

bool PresetStore::contains(const QString &kind, const QString &name) const
{
    return QFile::exists(path(kind, name));
}

bool PresetStore::save(const QString &kind, const QString &name, const QJsonObject &preset)
{
    if (name.trimmed().isEmpty() || !QDir().mkpath(m_folder + "/" + kind)) {
        return false;
    }
    auto object = preset;
    object["name"] = name;
    object["kind"] = kind;
    QSaveFile file(path(kind, name));
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    return file.commit();
}

QJsonObject PresetStore::load(const QString &kind, const QString &name) const
{
    QFile file(path(kind, name));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QJsonDocument::fromJson(file.readAll()).object();
}

bool PresetStore::rename(const QString &kind, const QString &from, const QString &to)
{
    const auto preset = load(kind, from);
    if (preset.isEmpty() || to.trimmed().isEmpty() || (to != from && contains(kind, to))) {
        return false;
    }
    if (to == from) {
        return true;
    }
    return save(kind, to, preset) && remove(kind, from);
}

bool PresetStore::remove(const QString &kind, const QString &name)
{
    return QFile::remove(path(kind, name));
}

QJsonObject PresetStore::readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const auto object = QJsonDocument::fromJson(file.readAll()).object();
    const auto kind = object.value("kind").toString();
    const bool known = kind == QLatin1String(IO) || kind == QLatin1String(LAYOUT) || kind == QLatin1String(ANALYSIS);
    if (!known || object.value("name").toString().trimmed().isEmpty()) {
        return {};
    }
    return object;
}

bool PresetStore::writeFile(const QString &path, const QJsonObject &preset)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    file.write(QJsonDocument(preset).toJson(QJsonDocument::Indented));
    return file.commit();
}

QString PresetStore::uniqueName(const QString &kind, const QString &base) const
{
    if (!contains(kind, base)) {
        return base;
    }
    for (int n = 2;; ++n) {
        const auto name = QString("%1 (%2)").arg(base).arg(n);
        if (!contains(kind, name)) {
            return name;
        }
    }
}
