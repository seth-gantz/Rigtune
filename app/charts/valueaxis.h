// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_VALUEAXIS_H
#define CHARTS_VALUEAXIS_H

#include <QObject>
#include <QtQml/qqmlregistration.h>

#include "chartgeometry.h"

namespace Charts {

// A linear axis: the Y axis of every plot, and the X axis of the time plots.
// Values are in display units (dB, degrees, percent, ms, s). Each plot type
// has its own default range (DESIGN.md §5.5); `reset()` returns to it.
class ValueAxis : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal min READ min WRITE setMin NOTIFY rangeChanged)
    Q_PROPERTY(qreal max READ max WRITE setMax NOTIFY rangeChanged)
    Q_PROPERTY(qreal defaultMin READ defaultMin WRITE setDefaultMin NOTIFY limitsChanged)
    Q_PROPERTY(qreal defaultMax READ defaultMax WRITE setDefaultMax NOTIFY limitsChanged)
    Q_PROPERTY(qreal lowerLimit READ lowerLimit WRITE setLowerLimit NOTIFY limitsChanged)
    Q_PROPERTY(qreal upperLimit READ upperLimit WRITE setUpperLimit NOTIFY limitsChanged)
    // true: min at the bottom (a Y axis); false: min at the left (an X axis)
    Q_PROPERTY(bool vertical READ vertical WRITE setVertical NOTIFY limitsChanged)
    // Tick steps to choose from instead of 1-2-5 (phase: 15, 30, 45, 90, 180)
    Q_PROPERTY(QList<qreal> steps READ steps WRITE setSteps NOTIFY limitsChanged)
    Q_PROPERTY(QString unit READ unit WRITE setUnit NOTIFY limitsChanged)

public:
    explicit ValueAxis(QObject *parent = nullptr);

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
    qreal defaultMin() const
    {
        return m_defaultMin;
    }
    qreal defaultMax() const
    {
        return m_defaultMax;
    }
    void setDefaultMin(qreal value);
    void setDefaultMax(qreal value);
    qreal lowerLimit() const
    {
        return m_lowerLimit;
    }
    qreal upperLimit() const
    {
        return m_upperLimit;
    }
    void setLowerLimit(qreal value);
    void setUpperLimit(qreal value);
    bool vertical() const
    {
        return m_vertical;
    }
    void setVertical(bool vertical);
    QList<qreal> steps() const
    {
        return m_steps;
    }
    void setSteps(const QList<qreal> &steps);
    QString unit() const
    {
        return m_unit;
    }
    void setUnit(const QString &unit);

    // value -> pixel for a plot `length` pixels high (or wide)
    LinearMap map(double length) const;
    // the grid lines and labels for `length` pixels, `spacing` apart at least
    void ticks(double length, double spacing, std::vector<double> &ticks) const;

    Q_INVOKABLE qreal toPosition(qreal value, qreal length) const;
    Q_INVOKABLE qreal toValue(qreal position, qreal length) const;
    // factor > 1 zooms in, around the value at `position`
    Q_INVOKABLE void zoom(qreal factor, qreal position, qreal length);
    Q_INVOKABLE void pan(qreal delta, qreal length);
    Q_INVOKABLE void reset();
    // min and max are parameters so that a QML binding re-evaluates when
    // they change
    Q_INVOKABLE QList<qreal> labels(qreal min, qreal max, qreal length, qreal spacing = 28) const;
    // the value with as many decimals as the tick step needs
    Q_INVOKABLE QString label(qreal value) const;

signals:
    void rangeChanged();
    void limitsChanged();

private:
    double m_min = 0;
    double m_max = 1;
    double m_defaultMin = 0;
    double m_defaultMax = 1;
    double m_lowerLimit = -1e6;
    double m_upperLimit = 1e6;
    bool m_vertical = true;
    QList<qreal> m_steps;
    QString m_unit;
    mutable double m_labelStep = 1;
};

} // namespace Charts

#endif // CHARTS_VALUEAXIS_H
