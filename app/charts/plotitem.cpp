// SPDX-License-Identifier: GPL-3.0-or-later
#include "plotitem.h"

#include <cstddef>

#include "abstract/source.h"
#include "chartstats.h"

namespace Charts {

static_assert(sizeof(Vertex) == sizeof(QSGGeometry::ColoredPoint2D), "vertex layout");
static_assert(offsetof(Vertex, r) == offsetof(QSGGeometry::ColoredPoint2D, r), "vertex layout");

TraceNode::TraceNode()
    : m_geometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), static_cast<int>(MINIMUM_CAPACITY))
{
    m_geometry.setDrawingMode(QSGGeometry::DrawTriangleStrip);
    copyPadded({}, reinterpret_cast<Vertex *>(m_geometry.vertexDataAsColoredPoint2D()), m_capacity);
    setGeometry(&m_geometry);
    setMaterial(&m_material);
}

void TraceNode::upload(const std::vector<Vertex> &vertices, QSGGeometry::DrawingMode mode)
{
    const size_t capacity = grownCapacity(m_capacity, vertices.size());
    if (capacity != m_capacity) {
        m_capacity = capacity;
        m_geometry.allocate(static_cast<int>(m_capacity));
    }
    m_geometry.setDrawingMode(mode);
    copyPadded(vertices, reinterpret_cast<Vertex *>(m_geometry.vertexDataAsColoredPoint2D()), m_capacity);
    markDirty(QSGNode::DirtyGeometry);
}

PlotItem::PlotItem(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setClip(true);
}

QList<ChartTrace *> PlotItem::traces() const
{
    QList<ChartTrace *> list;
    for (const auto &trace : m_traces) {
        if (trace) {
            list.append(trace);
        }
    }
    return list;
}

void PlotItem::setTraces(const QList<ChartTrace *> &traces)
{
    if (traces == this->traces()) {
        return;
    }
    for (const auto &connection : std::as_const(m_connections)) {
        disconnect(connection);
    }
    m_connections.clear();
    m_traces.clear();
    for (auto *trace : traces) {
        if (!trace) {
            continue;
        }
        m_traces.append(trace);
        m_connections.append(connect(trace, &ChartTrace::dataChanged, this, &QQuickItem::update));
        m_connections.append(connect(trace, &ChartTrace::styleChanged, this, &PlotItem::invalidateView));
        m_connections.append(connect(trace, &QObject::destroyed, this, &PlotItem::invalidateData));
    }
    invalidateData();
    emit tracesChanged();
}

void PlotItem::invalidateData()
{
    ++m_dataGeneration;
    update();
}

void PlotItem::invalidateView()
{
    ++m_viewGeneration;
    update();
}

void PlotItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        invalidateView();
    }
}

QSGNode *PlotItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    QSGNode *root = oldNode;
    if (!root) {
        // a new scene graph: the old nodes were deleted with it
        root = new QSGNode;
        m_nodes.clear();
        m_order.clear();
    }

    // the visible traces, the highlighted ones last so they draw on top
    m_newOrder.clear();
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto &trace : std::as_const(m_traces)) {
            if (!trace || !trace->visible() || trace->highlighted() != (pass == 1)) {
                continue;
            }
            auto *&node = m_nodes[trace.data()];
            if (!node) {
                node = new TraceNode;
            }
            m_newOrder.push_back(node);

            const auto &source = trace->source();
            const bool read = node->revision != trace->revision() || node->dataGeneration != m_dataGeneration;
            if (read) {
                if (source) {
                    source->lock();
                    {
                        ChartStats::LockTimer timer;
                        readSource(*node, *trace, source);
                    }
                    source->unlock();
                } else {
                    node->bands.clear();
                    node->points.clear();
                }
                node->revision = trace->revision();
                node->dataGeneration = m_dataGeneration;
            }
            if (read || node->viewGeneration != m_viewGeneration) {
                buildGeometry(*node, *trace);
                node->viewGeneration = m_viewGeneration;
            }
        }
    }

    // nodes of traces that are gone or hidden
    for (auto it = m_nodes.begin(); it != m_nodes.end();) {
        if (std::find(m_newOrder.begin(), m_newOrder.end(), it.value()) == m_newOrder.end()) {
            if (it.value()->parent()) {
                root->removeChildNode(it.value());
            }
            delete it.value();
            it = m_nodes.erase(it);
        } else {
            ++it;
        }
    }
    if (m_newOrder != m_order) {
        for (auto *node : m_newOrder) {
            if (node->parent()) {
                root->removeChildNode(node);
            }
        }
        for (auto *node : m_newOrder) {
            root->appendChildNode(node);
        }
        m_order = m_newOrder;
    }
    return root;
}

} // namespace Charts
