// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodels/layoutviewmodel.h"

#include <cmath>

#include <QJsonArray>

#include "persistence/settings.h"
#include "viewmodels/format.h"

namespace {

const int SMOOTHING_PPO[] = {0, 3, 6, 12, 24, 48};
constexpr int SMOOTHING_COUNT = 6;

QVariantMap plot(int type, double share)
{
    return {{"type", type}, {"share", share}};
}

} // namespace

LayoutViewModel::LayoutViewModel(Settings &settings, QObject *parent) : QObject(parent),
    m_settings(settings),
    m_layout(qBound(0, settings.layout(), static_cast<int>(Custom))),
    m_smoothing(qBound(0, settings.smoothing(), SMOOTHING_COUNT - 1))
{
}

int LayoutViewModel::layout() const
{
    return m_layout;
}

void LayoutViewModel::setLayout(int layout)
{
    if (layout < TransferFunction || layout > Custom || layout == m_layout) {
        return;
    }
    m_layout = layout;
    m_settings.setLayout(layout);
    setPresetName({});
    emit layoutChanged();
}

QStringList LayoutViewModel::layoutNames() const
{
    return {tr("Transfer function"), tr("RTA + SPL"), tr("Impulse"), tr("Spectrogram"), tr("Custom")};
}

QString LayoutViewModel::layoutName() const
{
    return layoutNames().value(m_layout);
}

QList<int> LayoutViewModel::plotTypes() const
{
    QList<int> types;
    for (const auto &entry : plots()) {
        types << entry.toMap()["type"].toInt();
    }
    return types;
}

// §5.2's table
QVariantList LayoutViewModel::plots() const
{
    switch (m_layout) {
    case TransferFunction:
        return {plot(Magnitude, 0.45), plot(Phase, 0.35), plot(Coherence, 0.20)};
    case RtaSpl:
        return {plot(Rta, 0.60), plot(SplPanel, 0.40)};
    case Impulse:
        return {plot(ImpulseResponse, 1.0)};
    case Spectrogram:
        return {plot(SpectrogramPlot, 0.70), plot(Rta, 0.30)};
    case Custom: {
        QVariantList list;
        for (int type : m_custom) {
            list << plot(type, 1.0 / m_custom.size());
        }
        return list;
    }
    }
    return {};
}

QVariantList LayoutViewModel::customPlots() const
{
    QVariantList list;
    for (int type : m_custom) {
        list << type;
    }
    return list;
}

void LayoutViewModel::setCustomPlots(const QVariantList &types)
{
    QList<int> custom;
    for (const auto &value : types) {
        const int type = value.toInt();
        if (type >= Magnitude && type <= SplPanel && !custom.contains(type) && custom.size() < MAX_PLOTS) {
            custom << type;
        }
    }
    if (custom.isEmpty()) {
        return;
    }
    const bool changed = custom != m_custom || m_layout != Custom;
    m_custom = custom;
    m_layout = Custom;
    m_settings.setLayout(Custom);
    if (changed) {
        setPresetName({});
        emit layoutChanged();
    }
}

QString LayoutViewModel::presetName() const
{
    return m_presetName;
}

void LayoutViewModel::setPresetName(const QString &name)
{
    if (name != m_presetName) {
        m_presetName = name;
        emit presetNameChanged();
    }
}

QStringList LayoutViewModel::plotTypeNames() const
{
    return {tr("Magnitude"), tr("Phase"), tr("Coherence"), tr("RTA"), tr("Group delay"), tr("Impulse"),
            tr("Step response"), tr("Level over time"), tr("Spectrogram"), tr("SPL")};
}

QString LayoutViewModel::plotSummary(const QVariantList &plots, int traces, double min, double max,
                                     double crosshair, bool pinned) const
{
    const auto names = plotTypeNames();
    QStringList shown;
    bool frequencyPlot = false;
    for (const auto &plot : plots) {
        const int type = plot.toMap().value(QStringLiteral("type"), plot).toInt();
        frequencyPlot = frequencyPlot || type <= GroupDelay || type == CompareDifference
                        || type == CompareDifferencePhase;
        QString name = type == CompareDifference        ? tr("Difference")
                       : type == CompareDifferencePhase ? tr("Phase difference")
                                                        : names.value(type);
        // "Magnitude and phase plots": capitals only first, and in RTA, SPL
        if (!shown.isEmpty() && name != name.toUpper()) {
            name[0] = name[0].toLower();
        }
        shown << name;
    }
    QStringList parts;
    if (shown.size() == 1) {
        parts << tr("%1 plot").arg(shown.first());
    } else if (!shown.isEmpty()) {
        const auto last = shown.takeLast();
        parts << tr("%1 and %2 plots").arg(shown.join(QStringLiteral(", ")), last);
    }
    parts << (traces == 1 ? tr("1 trace") : tr("%1 traces").arg(traces));
    if (frequencyPlot) {
        parts << tr("%1 to %2").arg(Format::spokenFrequency(min), Format::spokenFrequency(max));
        if (!std::isnan(crosshair)) {
            parts << (pinned ? tr("crosshair pinned at %1") : tr("crosshair at %1")).arg(Format::spokenFrequency(crosshair));
        }
    }
    return parts.join(QStringLiteral(", "));
}

int LayoutViewModel::smoothing() const
{
    return m_smoothing;
}

void LayoutViewModel::setSmoothing(int index)
{
    if (index < 0 || index >= SMOOTHING_COUNT || index == m_smoothing) {
        return;
    }
    m_smoothing = index;
    m_settings.setSmoothing(index);
    emit smoothingChanged();
}

QStringList LayoutViewModel::smoothingNames() const
{
    return {tr("Off"), tr("1/3 oct"), tr("1/6 oct"), tr("1/12 oct"), tr("1/24 oct"), tr("1/48 oct")};
}

int LayoutViewModel::pointsPerOctave() const
{
    return SMOOTHING_PPO[m_smoothing];
}

QJsonObject LayoutViewModel::toJson() const
{
    QJsonArray custom;
    for (int type : m_custom) {
        custom << type;
    }
    return {{"layout", m_layout}, {"custom", custom}, {"smoothing", m_smoothing}};
}

void LayoutViewModel::fromJson(const QJsonObject &object)
{
    if (object.isEmpty()) {
        return;
    }
    QVariantList custom;
    for (const auto &value : object["custom"].toArray()) {
        custom << value.toInt();
    }
    const int layout = object["layout"].toInt(TransferFunction);
    if (!custom.isEmpty()) {
        const int keep = m_layout;
        setCustomPlots(custom);
        m_layout = keep;
    }
    m_layout = -1;
    setLayout(layout);
    if (m_layout < 0) {
        m_layout = TransferFunction;
        emit layoutChanged();
    }
    setSmoothing(object["smoothing"].toInt(DEFAULT_SMOOTHING));
}
