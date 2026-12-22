// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_FREQUENCYPLOTITEM_H
#define CHARTS_FREQUENCYPLOTITEM_H

#include <QPointer>

#include "frequencyaxis.h"
#include "plotitem.h"
#include "valueaxis.h"

namespace Charts {

// Magnitude, phase, coherence, group delay and RTA plots (DESIGN.md §5.2):
// the band values come from Analysis::bandLevels() (docs/ARCHITECTURE.md
// T19), drawn as OSM drew them:
// * magnitude, phase, coherence and group delay as OSM's B-spline through
//   the band values (forEachSplineSegment()), magnitude and phase faded
//   where coherence is low;
// * the RTA as a line through the band values, or as bars.
// Values are shown in display units: dB, degrees, percent, ms.
class FrequencyPlotItem : public PlotItem
{
    Q_OBJECT
    QML_NAMED_ELEMENT(FrequencyPlot)
    Q_PROPERTY(Type type READ type WRITE setType NOTIFY settingsChanged)
    Q_PROPERTY(Charts::FrequencyAxis *axis READ axis WRITE setAxis NOTIFY axesChanged)
    Q_PROPERTY(Charts::ValueAxis *valueAxis READ valueAxis WRITE setValueAxis NOTIFY axesChanged)
    // 1/N octave smoothing; 0 is Off (every bin) (DESIGN.md §5.3)
    Q_PROPERTY(int pointsPerOctave READ pointsPerOctave WRITE setPointsPerOctave NOTIFY settingsChanged)
    // "Fade low-coherence data" (DESIGN.md §5.2): magnitude, phase and
    // group delay
    Q_PROPERTY(bool coherenceFade READ coherenceFade WRITE setCoherenceFade NOTIFY settingsChanged)
    Q_PROPERTY(qreal coherenceThreshold READ coherenceThreshold WRITE setCoherenceThreshold NOTIFY settingsChanged)
    Q_PROPERTY(CoherenceMode coherenceMode READ coherenceMode WRITE setCoherenceMode NOTIFY settingsChanged)
    Q_PROPERTY(bool magnitudeLinear READ magnitudeLinear WRITE setMagnitudeLinear NOTIFY settingsChanged)
    Q_PROPERTY(bool invert READ invert WRITE setInvert NOTIFY settingsChanged)
    Q_PROPERTY(qreal phaseRotation READ phaseRotation WRITE setPhaseRotation NOTIFY settingsChanged)
    // phase in 0..360 instead of -180..180
    Q_PROPERTY(bool phasePositive READ phasePositive WRITE setPhasePositive NOTIFY settingsChanged)
    Q_PROPERTY(RtaStyle rtaStyle READ rtaStyle WRITE setRtaStyle NOTIFY settingsChanged)
    // dB SPL (dBFS + 140) instead of dBFS
    Q_PROPERTY(bool rtaSpl READ rtaSpl WRITE setRtaSpl NOTIFY settingsChanged)
    Q_PROPERTY(bool showPeaks READ showPeaks WRITE setShowPeaks NOTIFY settingsChanged)

public:
    enum Type { Magnitude, Phase, Coherence, GroupDelay, Rta };
    Q_ENUM(Type)
    enum CoherenceMode { CoherenceNormal, CoherenceSquared, CoherenceSnr };
    Q_ENUM(CoherenceMode)
    enum RtaStyle { RtaLine, RtaBars };
    Q_ENUM(RtaStyle)

    // The alpha of the faded parts (DESIGN.md §9.4); OSM's was 0.
    static constexpr float COHERENCE_FLOOR = 0.2f;

    explicit FrequencyPlotItem(QQuickItem *parent = nullptr);

    Type type() const
    {
        return m_type;
    }
    void setType(Type type);
    FrequencyAxis *axis() const
    {
        return m_axis;
    }
    void setAxis(FrequencyAxis *axis);
    ValueAxis *valueAxis() const
    {
        return m_valueAxis;
    }
    void setValueAxis(ValueAxis *axis);
    int pointsPerOctave() const
    {
        return m_pointsPerOctave;
    }
    void setPointsPerOctave(int value);
    bool coherenceFade() const
    {
        return m_coherenceFade;
    }
    void setCoherenceFade(bool value);
    qreal coherenceThreshold() const
    {
        return m_coherenceThreshold;
    }
    void setCoherenceThreshold(qreal value);
    CoherenceMode coherenceMode() const
    {
        return m_coherenceMode;
    }
    void setCoherenceMode(CoherenceMode value);
    bool magnitudeLinear() const
    {
        return m_magnitudeLinear;
    }
    void setMagnitudeLinear(bool value);
    bool invert() const
    {
        return m_invert;
    }
    void setInvert(bool value);
    qreal phaseRotation() const
    {
        return m_phaseRotation;
    }
    void setPhaseRotation(qreal value);
    bool phasePositive() const
    {
        return m_phasePositive;
    }
    void setPhasePositive(bool value);
    RtaStyle rtaStyle() const
    {
        return m_rtaStyle;
    }
    void setRtaStyle(RtaStyle value);
    bool rtaSpl() const
    {
        return m_rtaSpl;
    }
    void setRtaSpl(bool value);
    bool showPeaks() const
    {
        return m_showPeaks;
    }
    void setShowPeaks(bool value);

    // The settings that decide what is drawn, copied for the render thread.
    struct Settings {
        Type type = Magnitude;
        int pointsPerOctave = 12;
        bool coherenceFade = true;
        float coherenceThreshold = 0.7f;
        CoherenceMode coherenceMode = CoherenceNormal;
        bool magnitudeLinear = false;
        bool invert = false;
        float phaseRotation = 0;
        bool phasePositive = false;
        RtaStyle rtaStyle = RtaLine;
        bool rtaSpl = false;
        bool showPeaks = false;
    };

    // The band quantity a plot reads, and the factor from it to display
    // units. Shared with ValuesTableModel.
    static Analysis::BandQuantity quantity(const Settings &settings);
    static float displayScale(const Settings &settings);

    // The geometry of one trace: band values in, vertices out (via the
    // strip or quad builder). Public for tests/tst_chartgeometry.
    static void build(const Settings &settings, const std::vector<Analysis::Band> &bands,
                      const LogMap &x, const LinearMap &y, double width, double height,
                      float lineWidth, const QColor &color, StripBuilder &strip, QuadBuilder &quads);

    // Where a trace is drawn at `frequency`, in the plot's units: the band
    // values interpolated as the values table reads them (straight between
    // band centres on the log axis, where build() draws a spline through
    // them), with the phase rotated and wrapped as drawn and an RTA bar's
    // top as one value across its band. NaN outside the bands. Public for
    // tests/tst_chartgeometry.
    static float displayValue(const Settings &settings, const std::vector<Analysis::Band> &bands,
                              double frequency);

    // The trace drawn nearest the point (x, y), at most `tolerance` pixels
    // above or below it, or null: what the pointer is over, for the hover
    // highlight (DESIGN.md §5.6). Of two at the same distance, the one
    // drawn on top. Reads the traces' bands on the GUI thread, as the
    // crosshair readout does.
    Q_INVOKABLE Charts::ChartTrace *traceNear(qreal x, qreal y, qreal tolerance);

signals:
    void settingsChanged();
    void axesChanged();

protected:
    void readSource(TraceNode &node, const ChartTrace &trace, const Shared::Source &source) override;
    void buildGeometry(TraceNode &node, const ChartTrace &trace) override;

private:
    void dataSettingChanged();
    void viewSettingChanged();
    Settings settings() const;

    std::vector<Analysis::Band> m_hitBands;   // traceNear()'s, kept to reuse

    QPointer<FrequencyAxis> m_axis;
    QPointer<ValueAxis> m_valueAxis;
    QMetaObject::Connection m_axisConnection;
    QMetaObject::Connection m_valueAxisConnection;

    Type m_type = Magnitude;
    int m_pointsPerOctave = 12;
    bool m_coherenceFade = true;
    qreal m_coherenceThreshold = 0.7;   // OSM's default
    CoherenceMode m_coherenceMode = CoherenceNormal;
    bool m_magnitudeLinear = false;
    bool m_invert = false;
    qreal m_phaseRotation = 0;
    bool m_phasePositive = false;
    RtaStyle m_rtaStyle = RtaLine;
    bool m_rtaSpl = false;
    bool m_showPeaks = false;
};

} // namespace Charts

#endif // CHARTS_FREQUENCYPLOTITEM_H
