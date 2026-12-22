// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodels/wavelengthviewmodel.h"

#include <cmath>
#include <limits>

#include "crosshairreadout.h"

WavelengthViewModel::WavelengthViewModel(QObject *parent) : QObject(parent)
{
}

double WavelengthViewModel::period() const
{
    return 1000 / m_frequency;
}

double WavelengthViewModel::wavelength() const
{
    const double metres = Charts::CrosshairReadout::SPEED_OF_SOUND / m_frequency;
    return m_feet ? metres / FOOT : metres;
}

double WavelengthViewModel::halfWavelength() const
{
    return wavelength() / 2;
}

QString WavelengthViewModel::lengthUnit() const
{
    return m_feet ? tr("ft") : tr("m");
}

void WavelengthViewModel::setFrequency(double hertz)
{
    if (!std::isfinite(hertz) || !(hertz > 0) || hertz == m_frequency) {
        return;
    }
    m_frequency = hertz;
    emit changed();
}

void WavelengthViewModel::setPeriod(double milliseconds)
{
    if (std::isfinite(milliseconds) && milliseconds > 0) {
        setFrequency(1000 / milliseconds);
    }
}

void WavelengthViewModel::setWavelength(double length)
{
    if (std::isfinite(length) && length > 0) {
        setFrequency(Charts::CrosshairReadout::SPEED_OF_SOUND / metres(length));
    }
}

void WavelengthViewModel::setHalfWavelength(double length)
{
    if (std::isfinite(length) && length > 0) {
        setWavelength(length * 2);
    }
}

void WavelengthViewModel::setFeet(bool feet)
{
    if (m_feet == feet) {
        return;
    }
    m_feet = feet;
    emit changed();
}

double WavelengthViewModel::metres(double length) const
{
    return m_feet ? length * FOOT : length;
}

QString WavelengthViewModel::number(double value)
{
    if (!std::isfinite(value)) {
        return {};
    }
    if (std::abs(value) >= 9999.5) {
        return QString::number(std::round(value), 'f', 0);
    }
    return QString::number(value, 'g', 4);
}

double WavelengthViewModel::parse(const QString &text)
{
    bool ok = false;
    const double value = QString(text).replace(QLatin1Char(','), QLatin1Char('.')).trimmed().toDouble(&ok);
    return ok ? value : std::numeric_limits<double>::quiet_NaN();
}
