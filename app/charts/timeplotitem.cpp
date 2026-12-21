// SPDX-License-Identifier: GPL-3.0-or-later
#include "timeplotitem.h"

#include <algorithm>

#include "abstract/source.h"
#include "analysis/levels.h"

namespace Charts {

TimePlotItem::TimePlotItem(QQuickItem *parent) : PlotItem(parent)
{
    m_clock.start();
}

#define CHARTS_SETTER(member, kind)   \
    if (member == value) {            \
        return;                       \
    }                                 \
    member = value;                   \
    kind##SettingChanged();

void TimePlotItem::setType(Type value)
{
    if (m_type != value) {
        ++m_historyGeneration;
    }
    CHARTS_SETTER(m_type, data)
}
void TimePlotItem::setImpulseLog(bool value)
{
    CHARTS_SETTER(m_impulseLog, data)
}
void TimePlotItem::setNormalize(bool value)
{
    CHARTS_SETTER(m_normalize, data)
}
void TimePlotItem::setStepZero(qreal value)
{
    CHARTS_SETTER(m_stepZero, data)
}
void TimePlotItem::setLevelCurve(LevelCurve value)
{
    if (m_levelCurve != value) {
        ++m_historyGeneration;
    }
    CHARTS_SETTER(m_levelCurve, data)
}
void TimePlotItem::setLevelTime(LevelTime value)
{
    if (m_levelTime != value) {
        ++m_historyGeneration;
    }
    CHARTS_SETTER(m_levelTime, data)
}
void TimePlotItem::setLevelPeak(bool value)
{
    if (m_levelPeak != value) {
        ++m_historyGeneration;
    }
    CHARTS_SETTER(m_levelPeak, data)
}
void TimePlotItem::setLevelSpl(bool value)
{
    if (m_levelSpl != value) {
        ++m_historyGeneration;
    }
    CHARTS_SETTER(m_levelSpl, data)
}

#undef CHARTS_SETTER

void TimePlotItem::setLevelPaused(bool value)
{
    if (m_levelPaused == value) {
        return;
    }
    m_pausedAt = static_cast<float>(m_clock.nsecsElapsed() / 1e9);
    m_levelPaused = value;
    viewSettingChanged();
}

void TimePlotItem::dataSettingChanged()
{
    invalidateData();
    emit settingsChanged();
}

void TimePlotItem::viewSettingChanged()
{
    invalidateView();
    emit settingsChanged();
}

void TimePlotItem::setTimeAxis(ValueAxis *axis)
{
    if (m_timeAxis == axis) {
        return;
    }
    disconnect(m_timeAxisConnection);
    m_timeAxis = axis;
    if (m_timeAxis) {
        m_timeAxisConnection = connect(m_timeAxis, &ValueAxis::rangeChanged, this, &TimePlotItem::invalidateView);
    }
    invalidateView();
    emit axesChanged();
}

void TimePlotItem::setValueAxis(ValueAxis *axis)
{
    if (m_valueAxis == axis) {
        return;
    }
    disconnect(m_valueAxisConnection);
    m_valueAxis = axis;
    if (m_valueAxis) {
        m_valueAxisConnection = connect(m_valueAxis, &ValueAxis::rangeChanged, this, &TimePlotItem::invalidateView);
    }
    invalidateView();
    emit axesChanged();
}

void TimePlotItem::readSource(TraceNode &node, const ChartTrace &trace, const Shared::Source &source)
{
    switch (m_type) {
    case Impulse:
        Analysis::impulseCurve(source, m_impulseLog ? Analysis::ImpulseScale::Log : Analysis::ImpulseScale::Linear,
                               m_normalize, node.points);
        return;
    case Step:
        Analysis::stepCurve(source, static_cast<float>(m_stepZero), node.points);
        return;
    case Level:
        break;
    }

    if (node.historyTime.size() != HISTORY) {
        node.historyTime.assign(HISTORY, 0.f);
        node.historyValue.assign(HISTORY, 0.f);
    }
    // another level setting starts a new history
    if (node.historyGeneration != m_historyGeneration) {
        node.historyGeneration = m_historyGeneration;
        node.historyCount = 0;
    }
    // a sample per source update; other reads (a new trace list) add none
    if (m_levelPaused || (node.revision == trace.revision() && node.historyCount)) {
        return;
    }
    Analysis::LevelSelection selection;
    selection.quantity = m_levelPeak ? Analysis::LevelQuantity::Peak : Analysis::LevelQuantity::RMS;
    switch (m_levelCurve) {
    case CurveA:
        selection.curve = Weighting::A;
        break;
    case CurveC:
        selection.curve = Weighting::C;
        break;
    case CurveZ:
        selection.curve = Weighting::Z;
        break;
    }
    selection.time = m_levelTime == Fast ? Meter::Fast : Meter::Slow;
    selection.scale = m_levelSpl ? Analysis::LevelScale::SPL : Analysis::LevelScale::dBFS;
    const float value = Analysis::currentLevel(*source, selection);

    node.historyHead = (node.historyHead + 1) % HISTORY;
    node.historyTime[node.historyHead] = static_cast<float>(m_clock.nsecsElapsed() / 1e9);
    node.historyValue[node.historyHead] = value;
    node.historyCount = std::min(node.historyCount + 1, HISTORY);
}

void TimePlotItem::buildGeometry(TraceNode &node, const ChartTrace &trace)
{
    const double w = width(), h = height();
    if (!m_timeAxis || !m_valueAxis || !(w > 0) || !(h > 0)) {
        node.upload({}, QSGGeometry::DrawTriangleStrip);
        return;
    }
    const auto x = m_timeAxis->map(w);
    const auto y = m_valueAxis->map(h);
    const auto lineWidth = static_cast<float>(trace.width());

    if (m_type != Level) {
        buildCurve(node.points, x, y, w, lineWidth, trace.color(), node.strip);
        node.upload(node.strip.vertices(), QSGGeometry::DrawTriangleStrip);
        return;
    }

    // the level history, oldest first, against seconds before now
    node.points.clear();
    const auto now = m_levelPaused ? m_pausedAt : static_cast<float>(m_clock.nsecsElapsed() / 1e9);
    for (size_t k = node.historyCount; k-- > 0;) {
        const size_t i = (node.historyHead + HISTORY - k) % HISTORY;
        node.points.push_back({node.historyTime[i] - now, node.historyValue[i]});
    }
    buildCurve(node.points, x, y, w, lineWidth, trace.color(), node.strip);
    node.upload(node.strip.vertices(), QSGGeometry::DrawTriangleStrip);
}

void TimePlotItem::buildCurve(const std::vector<Analysis::TimePoint> &points, const LinearMap &x,
                              const LinearMap &y, double width, float lineWidth, const QColor &color,
                              StripBuilder &strip)
{
    strip.reset(lineWidth, color, true);
    if (points.empty()) {
        strip.finish();
        return;
    }
    const double margin = lineWidth + 2.0;
    // times are in order: start one point before the view, stop one after
    auto first = std::lower_bound(points.begin(), points.end(), x.inverse(-margin),
    [](const Analysis::TimePoint &p, double time) {
        return p.time < time;
    });
    if (first != points.begin()) {
        --first;
    }
    for (auto it = first; it != points.end(); ++it) {
        const double px = x(it->time);
        strip.addPoint(static_cast<float>(px), static_cast<float>(y(it->value)));
        if (px > width + margin) {
            break;
        }
    }
    strip.finish();
}

} // namespace Charts
