// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_PLOTITEM_H
#define CHARTS_PLOTITEM_H

#include <QHash>
#include <QPointer>
#include <QQuickItem>
#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>

#include "analysis/bandlevels.h"
#include "analysis/timecurves.h"
#include "chartgeometry.h"
#include "charttrace.h"

namespace Charts {

// The scene-graph node of one trace, and what the plot keeps for it between
// frames. It lives on the render thread.
class TraceNode : public QSGGeometryNode
{
public:
    TraceNode();

    // Copies the vertices into the node's geometry. The vertex buffer only
    // grows; the unused end draws nothing (copyPadded()).
    void upload(const std::vector<Vertex> &vertices, QSGGeometry::DrawingMode mode);
    size_t capacity() const
    {
        return m_capacity;
    }

    // The geometry never has fewer vertices than this, even with nothing to
    // draw: Qt Quick's renderer (6.12) left out a node whose geometry had
    // no vertices when it was first rendered, and did not draw it once
    // vertices came (the level plot's first frame has one sample, so no
    // line; tst_chartrender levelHistoryIsDrawn).
    static constexpr size_t MINIMUM_CAPACITY = 4;

    // what was read last
    quint64 revision = 0;
    quint64 dataGeneration = 0;
    quint64 viewGeneration = 0;

    // buffers the plots fill; they keep their capacity
    std::vector<Analysis::Band> bands;
    std::vector<Analysis::TimePoint> points;
    StripBuilder strip;
    QuadBuilder quads;

    // level over time: a ring of samples (seconds since the plot started)
    std::vector<float> historyTime;
    std::vector<float> historyValue;
    size_t historyHead = 0;
    size_t historyCount = 0;
    quint64 historyGeneration = 0;

private:
    QSGGeometry m_geometry;
    QSGVertexColorMaterial m_material;
    size_t m_capacity = MINIMUM_CAPACITY;
};

// The base of the plots that draw one line (or set of bars) per trace:
// keeps a node per visible trace, reads a trace's source only when it has
// new data or the plot's settings change, and draws the selected trace on
// top (DESIGN.md §9.4).
//
// updatePaintNode() runs on the render thread while the GUI thread waits.
// It locks each source that has new data, copies what the plot needs
// (readSource()), unlocks, then builds the geometry from the copy
// (buildGeometry()), so the lock is held only for the copy
// (docs/ARCHITECTURE.md §5).
class PlotItem : public QQuickItem
{
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QList<Charts::ChartTrace *> traces READ traces WRITE setTraces NOTIFY tracesChanged)

public:
    explicit PlotItem(QQuickItem *parent = nullptr);

    QList<ChartTrace *> traces() const;
    void setTraces(const QList<ChartTrace *> &traces);

signals:
    void tracesChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

    // With the source's data lock held: copy what the plot draws into the
    // node's buffers.
    // node.revision is still that of the last read.
    virtual void readSource(TraceNode &node, const ChartTrace &trace, const Shared::Source &source) = 0;
    // Without the lock: build the node's geometry from its buffers.
    virtual void buildGeometry(TraceNode &node, const ChartTrace &trace) = 0;

    // A setting that changes what is read from the sources.
    void invalidateData();
    // A setting that changes only the drawing (axes, size, style).
    void invalidateView();

private:
    QList<QPointer<ChartTrace>> m_traces;
    QList<QMetaObject::Connection> m_connections;
    quint64 m_dataGeneration = 1;
    quint64 m_viewGeneration = 1;

    // render thread
    QHash<const ChartTrace *, TraceNode *> m_nodes;
    std::vector<TraceNode *> m_order;
    std::vector<TraceNode *> m_newOrder;
};

} // namespace Charts

#endif // CHARTS_PLOTITEM_H
