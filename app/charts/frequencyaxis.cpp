// SPDX-License-Identifier: GPL-3.0-or-later
#include "frequencyaxis.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Charts {

FrequencyAxis::FrequencyAxis(QObject *parent)
    : QObject(parent), m_crosshair(std::numeric_limits<double>::quiet_NaN())
{
}

void FrequencyAxis::setMin(qreal min)
{
    setRange(min, m_max);
}

void FrequencyAxis::setMax(qreal max)
{
    setRange(m_min, max);
}

void FrequencyAxis::setRange(qreal min, qreal max)
{
    if (!(min > 0) || !(max > 0)) {
        return;
    }
    if (min > max) {
        std::swap(min, max);
    }
    min = std::max<double>(min, LOWER_LIMIT);
    max = std::min<double>(max, UPPER_LIMIT);
    if (max / min < MINIMUM_SPAN) {
        const double centre = std::sqrt(min * max);
        const double half = std::sqrt(MINIMUM_SPAN);
        min = std::max(LOWER_LIMIT, centre / half);
        max = std::min(UPPER_LIMIT, min * MINIMUM_SPAN);
        min = max / MINIMUM_SPAN;
    }
    if (min == m_min && max == m_max) {
        return;
    }
    m_min = min;
    m_max = max;
    emit rangeChanged();
}

void FrequencyAxis::setCrosshair(qreal frequency)
{
    if (m_crosshair == frequency || (std::isnan(m_crosshair) && std::isnan(frequency))) {
        return;
    }
    m_crosshair = frequency;
    emit crosshairChanged();
}

void FrequencyAxis::setCrosshairPinned(bool pinned)
{
    if (m_pinned == pinned) {
        return;
    }
    m_pinned = pinned;
    emit crosshairChanged();
}

qreal FrequencyAxis::toPosition(qreal frequency, qreal width) const
{
    return map(width)(frequency);
}

qreal FrequencyAxis::toFrequency(qreal x, qreal width) const
{
    return map(width).inverse(x);
}

void FrequencyAxis::zoom(qreal factor, qreal x, qreal width)
{
    if (!(factor > 0) || !(width > 0)) {
        return;
    }
    // keep the frequency under x where it is
    const double anchor = std::log(toFrequency(x, width));
    const double lo = std::log(m_min), hi = std::log(m_max);
    double newLo = anchor - (anchor - lo) / factor;
    double newHi = anchor + (hi - anchor) / factor;
    // at a limit, the range keeps its new span inside the limits
    const double span = newHi - newLo;
    if (newLo < std::log(LOWER_LIMIT)) {
        newLo = std::log(LOWER_LIMIT);
        newHi = std::min(std::log(UPPER_LIMIT), newLo + span);
    }
    if (newHi > std::log(UPPER_LIMIT)) {
        newHi = std::log(UPPER_LIMIT);
        newLo = std::max(std::log(LOWER_LIMIT), newHi - span);
    }
    setRange(std::exp(newLo), std::exp(newHi));
}

void FrequencyAxis::pan(qreal dx, qreal width)
{
    if (!(width > 0)) {
        return;
    }
    double shift = -dx / width * std::log(m_max / m_min);
    const double lo = std::log(m_min), hi = std::log(m_max);
    shift = std::clamp(shift, std::log(LOWER_LIMIT) - lo, std::log(UPPER_LIMIT) - hi);
    setRange(std::exp(lo + shift), std::exp(hi + shift));
}

void FrequencyAxis::reset()
{
    setRange(DEFAULT_MIN, DEFAULT_MAX);
}

void FrequencyAxis::stepCrosshair(qreal octaves)
{
    const double from = std::isnan(m_crosshair) ? std::sqrt(m_min * m_max) : m_crosshair;
    setCrosshair(std::clamp(from * std::pow(2.0, octaves), m_min, m_max));
}

QList<qreal> FrequencyAxis::labels(qreal min, qreal max, qreal width, qreal spacing) const
{
    QList<qreal> result;
    if (!(width > 0)) {
        return result;
    }
    const LogMap position(min, max, 0, width);
    std::vector<double> ticks;
    for (int level = 2; level >= 0; --level) {
        logTicks(min, max, level, ticks);
        bool fits = true;
        for (size_t i = 1; i < ticks.size() && fits; ++i) {
            fits = position(ticks[i]) - position(ticks[i - 1]) >= spacing;
        }
        if (fits || level == 0) {
            break;
        }
    }
    result.reserve(static_cast<qsizetype>(ticks.size()));
    for (double t : ticks) {
        result.append(t);
    }
    return result;
}

QString FrequencyAxis::label(qreal frequency) const
{
    if (frequency >= 1000) {
        return QString::number(frequency / 1000, 'g', 3) + QStringLiteral("k");
    }
    return QString::number(frequency, 'g', 3);
}

} // namespace Charts
