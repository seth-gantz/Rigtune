// SPDX-License-Identifier: GPL-3.0-or-later
#include "persistence/settings.h"

#include <QLocale>
#include <QSettings>

Settings::Settings(const QString &path, QObject *parent) : QObject(parent),
    m_settings(path.isEmpty() ? std::make_unique<QSettings>()
                              : std::make_unique<QSettings>(path, QSettings::IniFormat))
{
}

Settings::~Settings()
{
    m_settings->sync();
}

QVariant Settings::value(const QString &key, const QVariant &fallback) const
{
    return m_settings->value(key, fallback);
}

void Settings::setValue(const QString &key, const QVariant &value)
{
    if (m_settings->value(key) == value) {
        return;
    }
    m_settings->setValue(key, value);
    emit changed();
}

int Settings::theme() const
{
    const int theme = value("appearance/theme", Dark).toInt();
    return theme >= Dark && theme <= System ? theme : Dark;
}

void Settings::setTheme(int theme)
{
    setValue("appearance/theme", theme);
}

int Settings::interfaceScale() const
{
    return qBound(100, value("appearance/scale", 100).toInt(), 200);
}

void Settings::setInterfaceScale(int percent)
{
    setValue("appearance/scale", qBound(100, percent, 200));
}

bool Settings::setupDone() const
{
    return value("setup/done", false).toBool();
}

void Settings::setSetupDone(bool done)
{
    setValue("setup/done", done);
}

double Settings::generatorLevel() const
{
    return qBound(-60.0, value("generator/level", -40.0).toDouble(), 0.0);
}

void Settings::setGeneratorLevel(double dBFS)
{
    setValue("generator/level", dBFS);
}

int Settings::generatorType() const
{
    return value("generator/type", 0).toInt();
}

void Settings::setGeneratorType(int type)
{
    setValue("generator/type", type);
}

bool Settings::autosave() const
{
    return value("session/autosave", true).toBool();
}

void Settings::setAutosave(bool on)
{
    setValue("session/autosave", on);
}

bool Settings::restoreLastSession() const
{
    return value("session/restoreLast", true).toBool();
}

void Settings::setRestoreLastSession(bool on)
{
    setValue("session/restoreLast", on);
}

QStringList Settings::recentFiles() const
{
    return value("session/recent").toStringList();
}

void Settings::addRecentFile(const QString &path)
{
    auto list = recentFiles();
    list.removeAll(path);
    list.prepend(path);
    while (list.size() > RECENT_FILES) {
        list.removeLast();
    }
    setValue("session/recent", list);
}

void Settings::clearRecentFiles()
{
    setValue("session/recent", QStringList {});
}

bool Settings::metricUnits() const
{
    return value("units/metric", QLocale::system().measurementSystem() == QLocale::MetricSystem).toBool();
}

void Settings::setMetricUnits(bool metric)
{
    setValue("units/metric", metric);
}

bool Settings::inspectorAdvancedOpen() const
{
    return value("inspector/advancedOpen", false).toBool();
}

void Settings::setInspectorAdvancedOpen(bool open)
{
    setValue("inspector/advancedOpen", open);
}

QRect Settings::windowGeometry() const
{
    return value("window/geometry").toRect();
}

bool Settings::windowMaximized() const
{
    return value("window/maximized", false).toBool();
}

bool Settings::windowFullScreen() const
{
    return value("window/fullScreen", false).toBool();
}

void Settings::setWindowGeometry(const QRect &geometry, bool maximized, bool fullScreen)
{
    setValue("window/geometry", geometry);
    setValue("window/maximized", maximized);
    setValue("window/fullScreen", fullScreen);
}

int Settings::layout() const
{
    return value("view/layout", 0).toInt();
}

void Settings::setLayout(int layout)
{
    setValue("view/layout", layout);
}

QString Settings::splTiles() const
{
    return value("view/splTiles").toString();
}

void Settings::setSplTiles(const QString &json)
{
    setValue("view/splTiles", json);
}

int Settings::smoothing() const
{
    return value("view/smoothing", 3).toInt();
}

void Settings::setSmoothing(int index)
{
    setValue("view/smoothing", index);
}

QStringList Settings::recentCommands() const
{
    return value("palette/recent").toStringList();
}

void Settings::setRecentCommands(const QStringList &ids)
{
    setValue("palette/recent", ids);
}

QString Settings::startupPreset() const
{
    return value("presets/startup").toString();
}

void Settings::setStartupPreset(const QString &name)
{
    setValue("presets/startup", name);
}

void Settings::sync()
{
    m_settings->sync();
}
