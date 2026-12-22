// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodels/format.h"

#include <cmath>

#include "chartgeometry.h"

namespace Format {

QString number(double value, int decimals)
{
    return Charts::formatNumber(value, decimals);
}

QString dB(double value, int decimals, const QString &unit)
{
    if (!std::isfinite(value) || value < -150) {
        return QStringLiteral("\u2212\u221e %1").arg(unit);
    }
    return QStringLiteral("%1 %2").arg(number(value, decimals), unit);
}

QString sampleRate(unsigned int rate)
{
    if (rate % 1000 == 0) {
        return QStringLiteral("%1 kHz").arg(rate / 1000);
    }
    return QStringLiteral("%1 kHz").arg(number(rate / 1000.0, 1));
}

QString frequency(double hertz)
{
    if (hertz >= 1000) {
        const double k = hertz / 1000.0;
        return QStringLiteral("%1 kHz").arg(number(k, k < 10 ? 2 : 1));
    }
    return QStringLiteral("%1 Hz").arg(number(hertz, hertz < 10 ? 1 : 0));
}

QString spokenFrequency(double hertz)
{
    // three significant figures, without trailing zeros: "20", "1.25", "31.5"
    if (hertz >= 1000) {
        return QStringLiteral("%1 kilohertz").arg(QString::number(hertz / 1000.0, 'g', 3));
    }
    return QStringLiteral("%1 hertz").arg(QString::number(hertz, 'g', 3));
}

} // namespace Format
