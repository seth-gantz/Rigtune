// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_FREQUENCYAXIS_H
#define CHARTS_FREQUENCYAXIS_H

#include <QObject>
#include <QtQml/qqmlregistration.h>

#include "chartgeometry.h"

namespace Charts {

// The logarithmic frequency axis that every frequency plot of a stack shares
// (docs/ARCHITECTURE.md §5, DESIGN.md §5.2 and §5.5): the visible range, its
// zoom and pan, and the crosshair frequency, so that zooming one plot zooms
// them all and the crosshair stays in line.
class FrequencyAxis : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal min READ min WRITE setMin NOTIFY rangeChanged)
    Q_PROPERTY(qreal max READ max WRITE setMax NOTIFY rangeChanged)
    Q_PROPERTY(qreal lowerLimit READ lowerLimit CONSTANT)
    Q_PROPERTY(qreal upperLimit READ upperLimit CONSTANT)
    // NaN when there is none
    Q_PROPERTY(qreal crosshair READ crosshair WRITE setCrosshair NOTIFY crosshairChanged)
    Q_PROPERTY(bool crosshairPinned READ crosshairPinned WRITE setCrosshairPinned NOTIFY crosshairChanged)

public:
    explicit FrequencyAxis(QObject *parent = nullptr);

    // OSM's limits and default range (src/chart/frequencybasedplot.cpp)
    static constexpr double LOWER_LIMIT = 12;
    static constexpr double UPPER_LIMIT = 96000;
    static constexpr double DEFAULT_MIN = 20;
    static constexpr double DEFAULT_MAX = 20000;
    static constexpr double MINIMUM_SPAN = 1.25;   // max / min when zoomed in fully

    qreal min() const
    {
        return m_min;
    }
    qreal max() const
    {
        return m_max;
    }
    void setMin(qreal min);
    void setMax(qreal max);
    Q_INVOKABLE void setRange(qreal min, qreal max);
    qreal lowerLimit() const
    {
        return LOWER_LIMIT;
    }
    qreal upperLimit() const
    {
        return UPPER_LIMIT;
    }

    qreal crosshair() const
    {
        return m_crosshair;
    }
    void setCrosshair(qreal frequency);
    bool crosshairPinned() const
    {
        return m_pinned;
    }
    void setCrosshairPinned(bool pinned);

    LogMap map(double width) const
    {
        return LogMap(m_min, m_max, 0, width);
    }

    Q_INVOKABLE qreal toPosition(qreal frequency, qreal width) const;
    Q_INVOKABLE qreal toFrequency(qreal x, qreal width) const;
    // factor > 1 zooms in, around the frequency at x
    Q_INVOKABLE void zoom(qreal factor, qreal x, qreal width);
    Q_INVOKABLE void pan(qreal dx, qreal width);
    Q_INVOKABLE void reset();
    // Moves the crosshair by a fraction of an octave (DESIGN.md §5.5 keys).
    Q_INVOKABLE void stepCrosshair(qreal octaves);

    // Label positions for a plot `width` pixels wide: the densest of 1-2-5,
    // 1..9 and halves per decade that keeps labels `spacing` pixels apart.
    // min and max are parameters so that a QML binding re-evaluates when
    // they change.
    Q_INVOKABLE QList<qreal> labels(qreal min, qreal max, qreal width, qreal spacing = 44) const;
    // "20", "500", "1k", "1.5k", "20k"
    Q_INVOKABLE QString label(qreal frequency) const;

signals:
    void rangeChanged();
    void crosshairChanged();

private:
    double m_min = DEFAULT_MIN;
    double m_max = DEFAULT_MAX;
    double m_crosshair;
    bool m_pinned = false;
};

} // namespace Charts

#endif // CHARTS_FREQUENCYAXIS_H
