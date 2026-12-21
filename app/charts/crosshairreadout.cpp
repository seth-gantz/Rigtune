// SPDX-License-Identifier: GPL-3.0-or-later
#include "crosshairreadout.h"

#include <cmath>
#include <limits>

#include "abstract/source.h"
#include "chartgeometry.h"
#include "valuestablemodel.h"

namespace Charts {

CrosshairReadout::CrosshairReadout(QObject *parent) : QObject(parent)
{
    // five times a second: fast enough to follow a live trace, and the
    // bands of 4 traces in 3 plots are read in well under a millisecond
    m_timer.setInterval(200);
    connect(&m_timer, &QTimer::timeout, this, &CrosshairReadout::refresh);
}

QList<ChartTrace *> CrosshairReadout::traces() const
{
    QList<ChartTrace *> list;
    for (const auto &trace : m_traces) {
        if (trace) {
            list.append(trace);
        }
    }
    return list;
}

void CrosshairReadout::setTraces(const QList<ChartTrace *> &traces)
{
    if (traces == this->traces()) {
        return;
    }
    for (const auto &trace : std::as_const(m_traces)) {
        if (trace) {
            disconnect(trace, nullptr, this, nullptr);
        }
    }
    m_traces.clear();
    for (auto *trace : traces) {
        if (trace) {
            m_traces.append(trace);
            // a rename, a new colour or hiding shows at once
            connect(trace, &ChartTrace::styleChanged, this, &CrosshairReadout::rowsChanged);
        }
    }
    refresh();
    emit settingsChanged();
}

void CrosshairReadout::setTypes(const QList<int> &types)
{
    if (m_types == types) {
        return;
    }
    m_types = types;
    refresh();
    emit settingsChanged();
}

void CrosshairReadout::setPointsPerOctave(int value)
{
    value = std::max(0, value);
    if (m_pointsPerOctave == value) {
        return;
    }
    m_pointsPerOctave = value;
    refresh();
    emit settingsChanged();
}

void CrosshairReadout::setRtaSpl(bool value)
{
    if (m_rtaSpl == value) {
        return;
    }
    m_rtaSpl = value;
    emit settingsChanged();
    emit rowsChanged();
}

void CrosshairReadout::setFrequency(qreal frequency)
{
    if (qFuzzyCompare(m_frequency, frequency) || !(frequency > 0)) {
        return;
    }
    m_frequency = frequency;
    emit frequencyChanged();
    emit rowsChanged();
}

void CrosshairReadout::setActive(bool active)
{
    if (active == m_timer.isActive()) {
        return;
    }
    if (active) {
        refresh();
        m_timer.start();
    } else {
        m_timer.stop();
    }
    emit settingsChanged();
}

void CrosshairReadout::setFeet(bool feet)
{
    if (m_feet == feet) {
        return;
    }
    m_feet = feet;
    emit settingsChanged();
    emit rowsChanged();
}

FrequencyPlotItem::Settings CrosshairReadout::settingsFor(int type) const
{
    FrequencyPlotItem::Settings settings;
    settings.type = static_cast<FrequencyPlotItem::Type>(type);
    settings.pointsPerOctave = m_pointsPerOctave;
    settings.rtaSpl = m_rtaSpl;
    return settings;
}

void CrosshairReadout::refresh()
{
    m_bands.resize(static_cast<size_t>(m_traces.size()));
    for (qsizetype t = 0; t < m_traces.size(); ++t) {
        auto &perType = m_bands[static_cast<size_t>(t)];
        perType.resize(static_cast<size_t>(m_types.size()));
        const auto &trace = m_traces[t];
        if (!trace || !trace->source()) {
            for (auto &bands : perType) {
                bands.clear();
            }
            continue;
        }
        const auto &source = trace->source();
        source->lock();
        for (qsizetype i = 0; i < m_types.size(); ++i) {
            Analysis::bandLevels(source, static_cast<unsigned int>(m_pointsPerOctave),
                                 FrequencyPlotItem::quantity(settingsFor(m_types[i])),
                                 perType[static_cast<size_t>(i)]);
        }
        source->unlock();
    }
    emit rowsChanged();
}

float CrosshairReadout::value(int trace, int typeIndex) const
{
    if (trace < 0 || static_cast<size_t>(trace) >= m_bands.size() || typeIndex < 0
            || typeIndex >= m_types.size()) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    const auto &perType = m_bands[static_cast<size_t>(trace)];
    if (static_cast<size_t>(typeIndex) >= perType.size()) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    return ValuesTableModel::valueAt(perType[static_cast<size_t>(typeIndex)], m_frequency,
                                     settingsFor(m_types[typeIndex]));
}

QString CrosshairReadout::period(double frequency)
{
    const double ms = 1000 / frequency;
    if (ms >= 1) {
        return formatNumber(ms, ms >= 10 ? 1 : 2) + QStringLiteral(" ms");
    }
    return formatNumber(ms * 1000, 0) + QStringLiteral(" µs");
}

QString CrosshairReadout::wavelength(double frequency, bool feet)
{
    const double metres = SPEED_OF_SOUND / frequency;
    if (feet) {
        const double ft = metres / 0.3048;
        if (ft >= 1) {
            return formatNumber(ft, ft >= 10 ? 1 : 2) + QStringLiteral(" ft");
        }
        return formatNumber(ft * 12, 1) + QStringLiteral(" in");
    }
    if (metres >= 1) {
        return formatNumber(metres, metres >= 10 ? 1 : 2) + QStringLiteral(" m");
    }
    return formatNumber(metres * 100, 1) + QStringLiteral(" cm");
}

QString CrosshairReadout::frequencyText() const
{
    if (m_frequency >= 1000) {
        return formatNumber(m_frequency / 1000, m_frequency >= 10000 ? 1 : 2) + QStringLiteral(" kHz");
    }
    return formatNumber(m_frequency, m_frequency >= 100 ? 0 : 1) + QStringLiteral(" Hz");
}

QString CrosshairReadout::periodText() const
{
    return period(m_frequency);
}

QString CrosshairReadout::wavelengthText() const
{
    return wavelength(m_frequency, m_feet);
}

QVariantList CrosshairReadout::rows() const
{
    QVariantList list;
    for (qsizetype t = 0; t < m_traces.size(); ++t) {
        const auto &trace = m_traces[t];
        if (!trace || !trace->visible()) {
            continue;
        }
        QStringList values;
        for (qsizetype i = 0; i < m_types.size(); ++i) {
            values.append(ValuesTableModel::formatValue(static_cast<FrequencyPlotItem::Type>(m_types[i]),
                                                        value(static_cast<int>(t), static_cast<int>(i))));
        }
        list.append(QVariantMap {
            {QStringLiteral("name"), trace->name()},
            {QStringLiteral("color"), trace->color()},
            {QStringLiteral("values"), values},
        });
    }
    return list;
}

} // namespace Charts
