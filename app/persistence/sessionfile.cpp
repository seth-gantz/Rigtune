// SPDX-License-Identifier: GPL-3.0-or-later
#include "persistence/sessionfile.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

namespace SessionFile {

QString formatId()
{
    return QStringLiteral(APP_ID ".session");
}

QString extension()
{
    return QStringLiteral("appsession");
}

bool write(const QString &path, const Content &content, QString *error)
{
    QJsonObject root;
    root["format"] = formatId();
    root["version"] = VERSION;
    root["engine"] = content.engine;
    root["app"] = content.app;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = QCoreApplication::translate("SessionFile", "Couldn't write %1: %2")
                     .arg(QFileInfo(path).fileName(), file.errorString());
        }
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    if (!file.commit()) {
        if (error) {
            *error = QCoreApplication::translate("SessionFile", "Couldn't write %1: %2")
                     .arg(QFileInfo(path).fileName(), file.errorString());
        }
        return false;
    }
    return true;
}

bool read(const QString &path, Content &content, QString *error)
{
    const auto name = QFileInfo(path).fileName();
    auto fail = [&](const QString &message) {
        if (error) {
            *error = message;
        }
        return false;
    };

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return fail(QCoreApplication::translate("SessionFile", "Couldn't open %1: %2").arg(name, file.errorString()));
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return fail(QCoreApplication::translate("SessionFile", "%1 isn't a session file, or it is damaged.").arg(name));
    }
    const auto root = document.object();
    if (root["format"].toString() != formatId() || !root["engine"].isObject()) {
        return fail(QCoreApplication::translate("SessionFile", "%1 isn't a session file, or it is damaged.").arg(name));
    }
    if (root["version"].toInt() > VERSION) {
        return fail(QCoreApplication::translate("SessionFile", "%1 was saved by a newer version. Update the app to open it.").arg(name));
    }
    content.engine = root["engine"].toObject();
    content.app = root["app"].toObject();
    return true;
}

} // namespace SessionFile
