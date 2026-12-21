// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_TIMEPLOTITEM_H
#define CHARTS_TIMEPLOTITEM_H

#include <QElapsedTimer>
#include <QPointer>

#include "plotitem.h"
#include "valueaxis.h"

namespace Charts {

// Impulse response, step response and level over time (DESIGN.md §5.2).
// Impulse and step come from Analysis::impulseCurve() and stepCurve() (OSM's
// expressions); the level is sampled from Analysis::currentLevel() each
// time a source updates, while the plot is shown, and drawn against seconds
// before now.
class TimePlotItem : public PlotItem
{
    Q_OBJECT
    QML_NAMED_ELEMENT(TimePlot)
    Q_PROPERTY(Type type READ type WRITE setType NOTIFY settingsChanged)
    Q_PROPERTY(Charts::ValueAxis *timeAxis READ timeAxis WRITE setTimeAxis NOTIFY axesChanged)
    Q_PROPERTY(Charts::ValueAxis *valueAxis READ valueAxis WRITE setValueAxis NOTIFY axesChanged)
    // impulse: 10 log10(v^2) instead of v
    Q_PROPERTY(bool impulseLog READ impulseLog WRITE setImpulseLog NOTIFY settingsChanged)
    Q_PROPERTY(bool normalize READ normalize WRITE setNormalize NOTIFY settingsChanged)
    // step: the time, in ms, where the step response reads 0
    Q_PROPERTY(qreal stepZero READ stepZero WRITE setStepZero NOTIFY settingsChanged)
    Q_PROPERTY(LevelCurve levelCurve READ levelCurve WRITE setLevelCurve NOTIFY settingsChanged)
    Q_PROPERTY(LevelTime levelTime READ levelTime WRITE setLevelTime NOTIFY settingsChanged)
    Q_PROPERTY(bool levelPeak READ levelPeak WRITE setLevelPeak NOTIFY settingsChanged)
    Q_PROPERTY(bool levelSpl READ levelSpl WRITE setLevelSpl NOTIFY settingsChanged)
    // level: no new samples, and the history stays where it was (§7)
    Q_PROPERTY(bool levelPaused READ levelPaused WRITE setLevelPaused NOTIFY settingsChanged)

public:
    enum Type { Impulse, Step, Level };
    Q_ENUM(Type)
    enum LevelCurve { CurveA, CurveC, CurveZ };
    Q_ENUM(LevelCurve)
    enum LevelTime { Fast, Slow };
    Q_ENUM(LevelTime)

    // Level samples kept per trace: 655 s at OSM's 80 ms, more than OSM's
    // longest history (600 s).
    static constexpr size_t HISTORY = 8192;

    explicit TimePlotItem(QQuickItem *parent = nullptr);

    Type type() const
    {
        return m_type;
    }
    void setType(Type type);
    ValueAxis *timeAxis() const
    {
        return m_timeAxis;
    }
    void setTimeAxis(ValueAxis *axis);
    ValueAxis *valueAxis() const
    {
        return m_valueAxis;
    }
    void setValueAxis(ValueAxis *axis);
    bool impulseLog() const
    {
        return m_impulseLog;
    }
    void setImpulseLog(bool value);
    bool normalize() const
    {
        return m_normalize;
    }
    void setNormalize(bool value);
    qreal stepZero() const
    {
        return m_stepZero;
    }
    void setStepZero(qreal value);
    LevelCurve levelCurve() const
    {
        return m_levelCurve;
    }
    void setLevelCurve(LevelCurve value);
    LevelTime levelTime() const
    {
        return m_levelTime;
    }
    void setLevelTime(LevelTime value);
    bool levelPeak() const
    {
        return m_levelPeak;
    }
    void setLevelPeak(bool value);
    bool levelSpl() const
    {
        return m_levelSpl;
    }
    void setLevelSpl(bool value);
    bool levelPaused() const
    {
        return m_levelPaused;
    }
    void setLevelPaused(bool value);

    // A curve of (time, value) points as one line: only the points in view
    // and one on each side; decimated when they are denser than the pixels.
    // Public for tests/tst_chartgeometry.
    static void buildCurve(const std::vector<Analysis::TimePoint> &points, const LinearMap &x,
                           const LinearMap &y, double width, float lineWidth, const QColor &color,
                           StripBuilder &strip);

signals:
    void settingsChanged();
    void axesChanged();

protected:
    void readSource(TraceNode &node, const ChartTrace &trace, const Shared::Source &source) override;
    void buildGeometry(TraceNode &node, const ChartTrace &trace) override;

private:
    void dataSettingChanged();
    void viewSettingChanged();

    QPointer<ValueAxis> m_timeAxis;
    QPointer<ValueAxis> m_valueAxis;
    QMetaObject::Connection m_timeAxisConnection;
    QMetaObject::Connection m_valueAxisConnection;
    QElapsedTimer m_clock;
    quint64 m_historyGeneration = 1;

    Type m_type = Impulse;
    bool m_impulseLog = false;
    bool m_normalize = true;
    qreal m_stepZero = 0;
    LevelCurve m_levelCurve = CurveA;
    LevelTime m_levelTime = Slow;
    bool m_levelPeak = false;
    bool m_levelSpl = true;
    bool m_levelPaused = false;
    float m_pausedAt = 0;   // seconds on m_clock
};

} // namespace Charts

#endif // CHARTS_TIMEPLOTITEM_H
