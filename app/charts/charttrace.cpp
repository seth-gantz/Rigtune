// SPDX-License-Identifier: GPL-3.0-or-later
#include "charttrace.h"

#include "abstract/source.h"

namespace Charts {

ChartTrace::ChartTrace(QObject *parent) : QObject(parent)
{
}

ChartTrace::ChartTrace(const Shared::Source &source, QObject *parent) : QObject(parent)
{
    setSource(source);
}

void ChartTrace::setName(const QString &name)
{
    if (m_name == name) {
        return;
    }
    m_name = name;
    emit styleChanged();
}

void ChartTrace::setColor(const QColor &color)
{
    if (m_color == color) {
        return;
    }
    m_color = color;
    emit styleChanged();
}

void ChartTrace::setVisible(bool visible)
{
    if (m_visible == visible) {
        return;
    }
    m_visible = visible;
    emit styleChanged();
}

void ChartTrace::setWidth(qreal width)
{
    if (m_width == width) {
        return;
    }
    m_width = width;
    emit styleChanged();
}

void ChartTrace::setHighlighted(bool highlighted)
{
    if (m_highlighted == highlighted) {
        return;
    }
    m_highlighted = highlighted;
    emit styleChanged();
}

void ChartTrace::setSource(const Shared::Source &source)
{
    if (m_source == source) {
        return;
    }
    disconnect(m_connection);
    m_source = source;
    if (m_source) {
        // readyRead comes from the source's compute thread; the trace and
        // the plots live on the GUI thread.
        m_connection = connect(m_source.get(), &Abstract::Source::readyRead,
                               this, &ChartTrace::sourceUpdated, Qt::QueuedConnection);
    }
    sourceUpdated();
}

void ChartTrace::sourceUpdated()
{
    ++m_revision;
    emit dataChanged();
}

} // namespace Charts
