// SPDX-License-Identifier: GPL-3.0-or-later
#include "griditem.h"

#include <cmath>

#include <QQuickWindow>

#include "plotitem.h"

namespace Charts {

GridItem::GridItem(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setClip(true);
}

void GridItem::reconnect()
{
    for (const auto &c : std::as_const(m_connections)) {
        disconnect(c);
    }
    m_connections.clear();
    if (m_frequencyAxis) {
        m_connections.append(connect(m_frequencyAxis, &FrequencyAxis::rangeChanged, this, &QQuickItem::update));
    }
    for (auto *axis : {m_xAxis.data(), m_yAxis.data()}) {
        if (axis) {
            m_connections.append(connect(axis, &ValueAxis::rangeChanged, this, &QQuickItem::update));
            m_connections.append(connect(axis, &ValueAxis::limitsChanged, this, &QQuickItem::update));
        }
    }
    update();
    emit changed();
}

void GridItem::setFrequencyAxis(FrequencyAxis *axis)
{
    if (m_frequencyAxis != axis) {
        m_frequencyAxis = axis;
        reconnect();
    }
}

void GridItem::setXAxis(ValueAxis *axis)
{
    if (m_xAxis != axis) {
        m_xAxis = axis;
        reconnect();
    }
}

void GridItem::setYAxis(ValueAxis *axis)
{
    if (m_yAxis != axis) {
        m_yAxis = axis;
        reconnect();
    }
}

#define CHARTS_GRID_SETTER(member)  \
    if (member == value) {          \
        return;                     \
    }                               \
    member = value;                 \
    update();                       \
    emit changed();

void GridItem::setColor(const QColor &value)
{
    CHARTS_GRID_SETTER(m_color)
}
void GridItem::setMarkers(const QList<qreal> &value)
{
    CHARTS_GRID_SETTER(m_markers)
}
void GridItem::setMarkerColor(const QColor &value)
{
    CHARTS_GRID_SETTER(m_markerColor)
}
void GridItem::setXSpacing(qreal value)
{
    CHARTS_GRID_SETTER(m_xSpacing)
}
void GridItem::setYSpacing(qreal value)
{
    CHARTS_GRID_SETTER(m_ySpacing)
}

#undef CHARTS_GRID_SETTER

void GridItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    update();
}

QSGNode *GridItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<TraceNode *>(oldNode);
    if (!node) {
        node = new TraceNode;
    }
    const double w = width(), h = height();
    const double dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    const double line = std::max(1.0, std::round(dpr)) / dpr;  // one logical pixel, whole device pixels
    auto snap = [dpr](double v) {
        return std::floor(v * dpr) / dpr;
    };

    m_lines.reset(m_color);
    if (m_frequencyAxis) {
        logTicks(m_frequencyAxis->min(), m_frequencyAxis->max(), 1, m_ticks);
        const auto x = m_frequencyAxis->map(w);
        for (double f : m_ticks) {
            const double px = snap(x(f));
            m_lines.addRect(static_cast<float>(px), 0, static_cast<float>(px + line), static_cast<float>(h));
        }
    } else if (m_xAxis) {
        m_xAxis->ticks(w, m_xSpacing, m_ticks);
        const auto x = m_xAxis->map(w);
        for (double v : m_ticks) {
            const double px = snap(x(v));
            m_lines.addRect(static_cast<float>(px), 0, static_cast<float>(px + line), static_cast<float>(h));
        }
    }
    if (m_yAxis) {
        m_yAxis->ticks(h, m_ySpacing, m_ticks);
        const auto y = m_yAxis->map(h);
        for (double v : m_ticks) {
            const double py = snap(y(v));
            m_lines.addRect(0, static_cast<float>(py), static_cast<float>(w), static_cast<float>(py + line));
        }
    }

    // dashes of 4 px with 4 px gaps
    m_dashes.reset(m_markerColor);
    if (m_yAxis) {
        const auto y = m_yAxis->map(h);
        for (double v : std::as_const(m_markers)) {
            const double py = snap(y(v));
            for (double px = 0; px < w; px += 8) {
                m_dashes.addRect(static_cast<float>(px), static_cast<float>(py),
                                 static_cast<float>(std::min(w, px + 4)), static_cast<float>(py + line));
            }
        }
    }

    m_vertices.clear();
    m_vertices.insert(m_vertices.end(), m_lines.vertices().begin(), m_lines.vertices().end());
    m_vertices.insert(m_vertices.end(), m_dashes.vertices().begin(), m_dashes.vertices().end());
    node->upload(m_vertices, QSGGeometry::DrawTriangles);
    return node;
}

} // namespace Charts
