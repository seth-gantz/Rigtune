// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodels/appearanceviewmodel.h"

#include <cmath>

#include <QGuiApplication>
#include <QStyleHints>

#include "persistence/settings.h"
#include "viewmodels/format.h"

namespace {

// DESIGN.md §9.2; Theme.qml carries the same values for QML.
const char *const DARK_SLOTS[] = {"#338ced", "#e76624", "#00a888", "#d28e05", "#e24d8b", "#0aac23", "#9887ef", "#eb6263"};
const char *const LIGHT_SLOTS[] = {"#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"};

constexpr double SPEED_OF_SOUND = 343.0;   // m/s, 20 °C (D9)

} // namespace

AppearanceViewModel::AppearanceViewModel(Settings &settings, QObject *parent) : QObject(parent),
    m_settings(settings),
    m_startScale(settings.interfaceScale())
{
    updateDark();
    if (auto *hints = QGuiApplication::styleHints()) {
        connect(hints, &QStyleHints::colorSchemeChanged, this, &AppearanceViewModel::updateDark);
    }
}

int AppearanceViewModel::theme() const
{
    return m_settings.theme();
}

void AppearanceViewModel::setTheme(int theme)
{
    if (theme == this->theme() || theme < Dark || theme > System) {
        return;
    }
    m_settings.setTheme(theme);
    emit themeChanged();
    updateDark();
}

bool AppearanceViewModel::dark() const
{
    return m_dark;
}

void AppearanceViewModel::updateDark()
{
    bool dark = true;
    switch (theme()) {
    case Light:
        dark = false;
        break;
    case System:
        dark = !QGuiApplication::styleHints()
               || QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
        break;
    default:
        break;
    }
    if (dark != m_dark) {
        m_dark = dark;
        emit darkChanged();
    }
}

int AppearanceViewModel::interfaceScale() const
{
    return m_settings.interfaceScale();
}

void AppearanceViewModel::setInterfaceScale(int percent)
{
    if (percent == interfaceScale()) {
        return;
    }
    m_settings.setInterfaceScale(percent);
    emit interfaceScaleChanged();
}

bool AppearanceViewModel::restartNeeded() const
{
    return interfaceScale() != m_startScale;
}

bool AppearanceViewModel::metricUnits() const
{
    return m_settings.metricUnits();
}

void AppearanceViewModel::setMetricUnits(bool metric)
{
    if (metric == metricUnits()) {
        return;
    }
    m_settings.setMetricUnits(metric);
    emit metricUnitsChanged();
}

QColor AppearanceViewModel::slotColor(int slot) const
{
    return slotColor(slot, m_dark);
}

QColor AppearanceViewModel::slotColor(int slot, bool dark)
{
    if (slot < 0 || slot >= SLOTS) {
        return {};
    }
    return QColor(dark ? DARK_SLOTS[slot] : LIGHT_SLOTS[slot]);
}

int AppearanceViewModel::slotOf(const QColor &color)
{
    const auto rgb = color.rgb();
    for (int slot = 0; slot < SLOTS; ++slot) {
        if (QColor(DARK_SLOTS[slot]).rgb() == rgb || QColor(LIGHT_SLOTS[slot]).rgb() == rgb) {
            return slot;
        }
    }
    return -1;
}

QString AppearanceViewModel::distanceText(double milliseconds) const
{
    const double metres = milliseconds / 1000.0 * SPEED_OF_SOUND;
    if (metricUnits()) {
        return tr("%1 m").arg(Format::number(metres, 2));
    }
    return tr("%1 ft").arg(Format::number(metres / 0.3048, 1));
}

QString AppearanceViewModel::delayText(double milliseconds) const
{
    return tr("%1 ms (%2)").arg(Format::number(milliseconds, 2), distanceText(milliseconds));
}
