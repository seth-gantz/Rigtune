// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_CHARTTRACE_H
#define CHARTS_CHARTTRACE_H

#include <QColor>
#include <QObject>
#include <QtQml/qqmlregistration.h>

#include "shared/source_shared.h"

namespace Charts {

// One trace as the plots see it: how to draw it, and the engine source it
// reads. QML sees the style only; the source handle stays in C++
// (docs/ARCHITECTURE.md §1 rule 2). The view models create these.
class ChartTrace : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Traces come from a view model")
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY styleChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY styleChanged)
    Q_PROPERTY(bool visible READ visible WRITE setVisible NOTIFY styleChanged)
    // 2 px, 3 px when selected (DESIGN.md §9.4)
    Q_PROPERTY(qreal width READ width WRITE setWidth NOTIFY styleChanged)
    // the selected trace: drawn on top
    Q_PROPERTY(bool highlighted READ highlighted WRITE setHighlighted NOTIFY styleChanged)

public:
    explicit ChartTrace(QObject *parent = nullptr);
    ChartTrace(const Shared::Source &source, QObject *parent = nullptr);

    QString name() const
    {
        return m_name;
    }
    void setName(const QString &name);
    QColor color() const
    {
        return m_color;
    }
    void setColor(const QColor &color);
    bool visible() const
    {
        return m_visible;
    }
    void setVisible(bool visible);
    qreal width() const
    {
        return m_width;
    }
    void setWidth(qreal width);
    bool highlighted() const
    {
        return m_highlighted;
    }
    void setHighlighted(bool highlighted);

    const Shared::Source &source() const
    {
        return m_source;
    }
    void setSource(const Shared::Source &source);

    // Counts the source's updates (and source changes), on the GUI thread.
    // A plot reads the source again when this has moved on.
    quint64 revision() const
    {
        return m_revision;
    }

signals:
    void styleChanged();
    void dataChanged();

private:
    void sourceUpdated();

    Shared::Source m_source;
    QMetaObject::Connection m_connection;
    QString m_name;
    QColor m_color = Qt::white;
    qreal m_width = 2;
    quint64 m_revision = 1;
    bool m_visible = true;
    bool m_highlighted = false;
};

} // namespace Charts

#endif // CHARTS_CHARTTRACE_H
