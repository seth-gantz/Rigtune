// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_GRIDITEM_H
#define CHARTS_GRIDITEM_H

#include <QColor>
#include <QPointer>
#include <QQuickItem>

#include "chartgeometry.h"
#include "frequencyaxis.h"
#include "valueaxis.h"

namespace Charts {

// A plot's grid (DESIGN.md §9.1 `grid`): vertical lines on the frequency
// axis (1 to 9 per decade) or on a linear X axis, horizontal lines on the Y
// axis, at the ticks the axis labels use; and dashed marker lines, such as
// the coherence threshold (§9.4). Lines are one pixel at any scale,
// aligned to device pixels.
class GridItem : public QQuickItem
{
    Q_OBJECT
    QML_NAMED_ELEMENT(PlotGrid)
    Q_PROPERTY(Charts::FrequencyAxis *frequencyAxis READ frequencyAxis WRITE setFrequencyAxis NOTIFY changed)
    Q_PROPERTY(Charts::ValueAxis *xAxis READ xAxis WRITE setXAxis NOTIFY changed)
    Q_PROPERTY(Charts::ValueAxis *yAxis READ yAxis WRITE setYAxis NOTIFY changed)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY changed)
    Q_PROPERTY(QList<qreal> markers READ markers WRITE setMarkers NOTIFY changed)
    Q_PROPERTY(QColor markerColor READ markerColor WRITE setMarkerColor NOTIFY changed)
    // the label spacing of the axes (the QML labels pass the same)
    Q_PROPERTY(qreal xSpacing READ xSpacing WRITE setXSpacing NOTIFY changed)
    Q_PROPERTY(qreal ySpacing READ ySpacing WRITE setYSpacing NOTIFY changed)

public:
    explicit GridItem(QQuickItem *parent = nullptr);

    FrequencyAxis *frequencyAxis() const
    {
        return m_frequencyAxis;
    }
    void setFrequencyAxis(FrequencyAxis *axis);
    ValueAxis *xAxis() const
    {
        return m_xAxis;
    }
    void setXAxis(ValueAxis *axis);
    ValueAxis *yAxis() const
    {
        return m_yAxis;
    }
    void setYAxis(ValueAxis *axis);
    QColor color() const
    {
        return m_color;
    }
    void setColor(const QColor &color);
    QList<qreal> markers() const
    {
        return m_markers;
    }
    void setMarkers(const QList<qreal> &markers);
    QColor markerColor() const
    {
        return m_markerColor;
    }
    void setMarkerColor(const QColor &color);
    qreal xSpacing() const
    {
        return m_xSpacing;
    }
    void setXSpacing(qreal value);
    qreal ySpacing() const
    {
        return m_ySpacing;
    }
    void setYSpacing(qreal value);

signals:
    void changed();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    void reconnect();

    QPointer<FrequencyAxis> m_frequencyAxis;
    QPointer<ValueAxis> m_xAxis;
    QPointer<ValueAxis> m_yAxis;
    QList<QMetaObject::Connection> m_connections;
    QColor m_color = Qt::gray;
    QList<qreal> m_markers;
    QColor m_markerColor = Qt::gray;
    qreal m_xSpacing = 60;
    qreal m_ySpacing = 28;

    // render thread
    std::vector<double> m_ticks;
    QuadBuilder m_lines;
    QuadBuilder m_dashes;
    std::vector<Vertex> m_vertices;
};

} // namespace Charts

#endif // CHARTS_GRIDITEM_H
