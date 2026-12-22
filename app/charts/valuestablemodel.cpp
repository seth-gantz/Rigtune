// SPDX-License-Identifier: GPL-3.0-or-later
#include "valuestablemodel.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <QClipboard>
#include <QGuiApplication>

#include "abstract/source.h"
#include "analysis/levels.h"

namespace Charts {

ValuesTableModel::ValuesTableModel(QObject *parent) : QAbstractTableModel(parent)
{
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &ValuesTableModel::refresh);
}

const QList<qreal> &ValuesTableModel::frequencies()
{
    static const QList<qreal> list = {
        20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800,
        1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000
    };
    return list;
}

QList<ChartTrace *> ValuesTableModel::traces() const
{
    QList<ChartTrace *> list;
    for (const auto &trace : m_traces) {
        if (trace) {
            list.append(trace);
        }
    }
    return list;
}

void ValuesTableModel::setTraces(const QList<ChartTrace *> &traces)
{
    if (traces == this->traces()) {
        return;
    }
    m_traces.clear();
    for (auto *trace : traces) {
        if (trace) {
            m_traces.append(trace);
        }
    }
    refresh();
    emit settingsChanged();
}

void ValuesTableModel::setType(FrequencyPlotItem::Type type)
{
    if (m_settings.type == type) {
        return;
    }
    m_settings.type = type;
    refresh();
    emit settingsChanged();
}

void ValuesTableModel::setPointsPerOctave(int value)
{
    if (m_settings.pointsPerOctave == value) {
        return;
    }
    m_settings.pointsPerOctave = std::max(0, value);
    refresh();
    emit settingsChanged();
}

void ValuesTableModel::setActive(bool active)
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

void ValuesTableModel::refresh()
{
    beginResetModel();
    const auto &fs = frequencies();
    m_values.assign(static_cast<size_t>(m_traces.size()),
                    std::vector<float>(static_cast<size_t>(fs.size()), std::numeric_limits<float>::quiet_NaN()));
    const auto quantity = FrequencyPlotItem::quantity(m_settings);
    for (qsizetype t = 0; t < m_traces.size(); ++t) {
        const auto &trace = m_traces[t];
        if (!trace || !trace->source()) {
            continue;
        }
        const auto &source = trace->source();
        source->lock();
        Analysis::bandLevels(source, static_cast<unsigned int>(m_settings.pointsPerOctave), quantity, m_bands);
        source->unlock();

        for (qsizetype r = 0; r < fs.size(); ++r) {
            m_values[static_cast<size_t>(t)][static_cast<size_t>(r)] = valueAt(m_bands, fs[r], m_settings);
        }
    }
    endResetModel();
}

float ValuesTableModel::valueAt(const std::vector<Analysis::Band> &bands, double frequency,
                                const FrequencyPlotItem::Settings &settings)
{
    const auto it = std::find_if(bands.cbegin(), bands.cend(), [frequency](const Analysis::Band &band) {
        return !(band.centre < frequency);
    });
    if (it == bands.cbegin() || it == bands.cend()) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    const auto &a = *(it - 1), &b = *it;
    const auto u = static_cast<float>((std::log(frequency) - std::log(a.centre))
                                      / (std::log(b.centre) - std::log(a.centre)));
    if (settings.type == FrequencyPlotItem::Phase) {
        const Complex z = a.phase + (b.phase - a.phase) * u;
        return std::atan2(z.imag, z.real) * static_cast<float>(180 / M_PI);
    }
    const float offset = settings.type == FrequencyPlotItem::Rta && settings.rtaSpl ? Analysis::SPL_OFFSET : 0.f;
    return (a.value + (b.value - a.value) * u) * FrequencyPlotItem::displayScale(settings) + offset;
}

float ValuesTableModel::value(int row, int column) const
{
    const auto t = static_cast<size_t>(column - 1);
    if (column < 1 || t >= m_values.size() || row < 0 || static_cast<size_t>(row) >= m_values[t].size()) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    return m_values[t][static_cast<size_t>(row)];
}

int ValuesTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(frequencies().size());
}

int ValuesTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 1 + static_cast<int>(m_traces.size());
}

QString ValuesTableModel::formatValue(FrequencyPlotItem::Type type, float value)
{
    if (std::isnan(value)) {
        return QStringLiteral("–");
    }
    switch (type) {
    case FrequencyPlotItem::Magnitude:
    case FrequencyPlotItem::Rta:
        return formatNumber(static_cast<double>(value), 1) + QStringLiteral(" dB");
    case FrequencyPlotItem::Phase:
        return formatNumber(static_cast<double>(value), 0) + QStringLiteral("°");
    case FrequencyPlotItem::Coherence:
        return formatNumber(static_cast<double>(value), 0) + QStringLiteral(" %");
    case FrequencyPlotItem::GroupDelay:
        return formatNumber(static_cast<double>(value), 2) + QStringLiteral(" ms");
    }
    return QString::number(static_cast<double>(value));
}

QVariant ValuesTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || role != Qt::DisplayRole) {
        return {};
    }
    if (index.column() == 0) {
        const double f = frequencies().value(index.row());
        return f >= 1000 ? QStringLiteral("%1 kHz").arg(f / 1000) : QStringLiteral("%1 Hz").arg(f);
    }
    return formatValue(m_settings.type, value(index.row(), index.column()));
}

QString ValuesTableModel::toText() const
{
    QStringList lines;
    QStringList cells;
    for (int column = 0; column < columnCount(); ++column) {
        cells << headerData(column, Qt::Horizontal).toString();
    }
    lines << cells.join(QLatin1Char('\t'));
    for (int row = 0; row < rowCount(); ++row) {
        cells.clear();
        for (int column = 0; column < columnCount(); ++column) {
            cells << data(index(row, column)).toString();
        }
        lines << cells.join(QLatin1Char('\t'));
    }
    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

void ValuesTableModel::copy() const
{
    if (auto *clipboard = QGuiApplication::clipboard()) {
        clipboard->setText(toText());
    }
}

QVariant ValuesTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal) {
        return {};
    }
    if (section == 0) {
        return tr("Frequency");
    }
    const auto t = section - 1;
    if (t < m_traces.size() && m_traces[t]) {
        return m_traces[t]->name();
    }
    return {};
}

} // namespace Charts
