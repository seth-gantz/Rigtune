// SPDX-License-Identifier: GPL-3.0-or-later
#include "valueaxis.h"

#include <algorithm>
#include <cmath>

namespace Charts {

ValueAxis::ValueAxis(QObject *parent) : QObject(parent)
{
}

void ValueAxis::setMin(qreal min)
{
    setRange(min, m_max);
}

void ValueAxis::setMax(qreal max)
{
    setRange(m_min, max);
}

void ValueAxis::setRange(qreal min, qreal max)
{
    if (std::isnan(min) || std::isnan(max)) {
        return;
    }
    if (min > max) {
        std::swap(min, max);
    }
    min = std::max<double>(min, m_lowerLimit);
    max = std::min<double>(max, m_upperLimit);
    // keep a range a little larger than the rounding of the labels
    const double minimum = std::max(1e-6, (m_upperLimit - m_lowerLimit) * 1e-5);
    if (max - min < minimum) {
        const double centre = (min + max) / 2;
        min = centre - minimum / 2;
        max = centre + minimum / 2;
    }
    if (min == m_min && max == m_max) {
        return;
    }
    m_min = min;
    m_max = max;
    emit rangeChanged();
}

void ValueAxis::setDefaultMin(qreal value)
{
    if (m_defaultMin == value) {
        return;
    }
    m_defaultMin = value;
    emit limitsChanged();
}

void ValueAxis::setDefaultMax(qreal value)
{
    if (m_defaultMax == value) {
        return;
    }
    m_defaultMax = value;
    emit limitsChanged();
}

void ValueAxis::setLowerLimit(qreal value)
{
    if (m_lowerLimit == value) {
        return;
    }
    m_lowerLimit = value;
    emit limitsChanged();
}

void ValueAxis::setUpperLimit(qreal value)
{
    if (m_upperLimit == value) {
        return;
    }
    m_upperLimit = value;
    emit limitsChanged();
}

void ValueAxis::setVertical(bool vertical)
{
    if (m_vertical == vertical) {
        return;
    }
    m_vertical = vertical;
    emit limitsChanged();
}

void ValueAxis::setSteps(const QList<qreal> &steps)
{
    if (m_steps == steps) {
        return;
    }
    m_steps = steps;
    emit limitsChanged();
}

void ValueAxis::setUnit(const QString &unit)
{
    if (m_unit == unit) {
        return;
    }
    m_unit = unit;
    emit limitsChanged();
}

LinearMap ValueAxis::map(double length) const
{
    return m_vertical ? LinearMap(m_min, m_max, length, 0) : LinearMap(m_min, m_max, 0, length);
}

void ValueAxis::ticks(double length, double spacing, std::vector<double> &ticks) const
{
    ticks.clear();
    if (!(length > 0)) {
        return;
    }
    const double minimumStep = (m_max - m_min) * spacing / length;
    std::vector<double> fixed(m_steps.begin(), m_steps.end());
    const double step = niceStep(minimumStep, fixed);
    m_labelStep = step;
    linearTicks(m_min, m_max, step, ticks);
}

qreal ValueAxis::toPosition(qreal value, qreal length) const
{
    return map(length)(value);
}

qreal ValueAxis::toValue(qreal position, qreal length) const
{
    return map(length).inverse(position);
}

void ValueAxis::zoom(qreal factor, qreal position, qreal length)
{
    if (!(factor > 0) || !(length > 0)) {
        return;
    }
    const double anchor = toValue(position, length);
    double lo = anchor - (anchor - m_min) / factor;
    double hi = anchor + (m_max - anchor) / factor;
    const double span = hi - lo;
    if (lo < m_lowerLimit) {
        lo = m_lowerLimit;
        hi = std::min(m_upperLimit, lo + span);
    }
    if (hi > m_upperLimit) {
        hi = m_upperLimit;
        lo = std::max(m_lowerLimit, hi - span);
    }
    setRange(lo, hi);
}

void ValueAxis::pan(qreal delta, qreal length)
{
    if (!(length > 0)) {
        return;
    }
    double shift = (m_vertical ? delta : -delta) / length * (m_max - m_min);
    shift = std::clamp(shift, m_lowerLimit - m_min, m_upperLimit - m_max);
    setRange(m_min + shift, m_max + shift);
}

void ValueAxis::reset()
{
    setRange(m_defaultMin, m_defaultMax);
}

QList<qreal> ValueAxis::labels(qreal min, qreal max, qreal length, qreal spacing) const
{
    Q_UNUSED(min)
    Q_UNUSED(max)
    std::vector<double> values;
    ticks(length, spacing, values);
    return QList<qreal>(values.begin(), values.end());
}

QString ValueAxis::label(qreal value) const
{
    int decimals = 0;
    for (double step = m_labelStep; decimals < 4 && std::abs(step - std::round(step)) > 1e-6; step *= 10) {
        ++decimals;
    }
    return formatNumber(value, decimals);
}

} // namespace Charts
