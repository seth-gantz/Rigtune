// SPDX-License-Identifier: GPL-3.0-or-later
#include "frequencyplotitem.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "abstract/source.h"
#include "analysis/levels.h"
#include "valuestablemodel.h"

namespace Charts {

FrequencyPlotItem::FrequencyPlotItem(QQuickItem *parent) : PlotItem(parent)
{
}

#define CHARTS_SETTER(Name, member, kind)   \
    if (member == value) {                  \
        return;                             \
    }                                       \
    member = value;                         \
    kind##SettingChanged();

void FrequencyPlotItem::setType(Type value)
{
    CHARTS_SETTER(Type, m_type, data)
}
void FrequencyPlotItem::setPointsPerOctave(int value)
{
    value = std::max(0, value);
    CHARTS_SETTER(PointsPerOctave, m_pointsPerOctave, data)
}
void FrequencyPlotItem::setCoherenceFade(bool value)
{
    CHARTS_SETTER(CoherenceFade, m_coherenceFade, view)
}
void FrequencyPlotItem::setCoherenceThreshold(qreal value)
{
    CHARTS_SETTER(CoherenceThreshold, m_coherenceThreshold, view)
}
void FrequencyPlotItem::setCoherenceMode(CoherenceMode value)
{
    CHARTS_SETTER(CoherenceMode, m_coherenceMode, data)
}
void FrequencyPlotItem::setMagnitudeLinear(bool value)
{
    CHARTS_SETTER(MagnitudeLinear, m_magnitudeLinear, data)
}
void FrequencyPlotItem::setInvert(bool value)
{
    CHARTS_SETTER(Invert, m_invert, data)
}
void FrequencyPlotItem::setPhaseRotation(qreal value)
{
    CHARTS_SETTER(PhaseRotation, m_phaseRotation, view)
}
void FrequencyPlotItem::setPhasePositive(bool value)
{
    CHARTS_SETTER(PhasePositive, m_phasePositive, view)
}
void FrequencyPlotItem::setRtaStyle(RtaStyle value)
{
    CHARTS_SETTER(RtaStyle, m_rtaStyle, view)
}
void FrequencyPlotItem::setRtaSpl(bool value)
{
    CHARTS_SETTER(RtaSpl, m_rtaSpl, view)
}
void FrequencyPlotItem::setShowPeaks(bool value)
{
    CHARTS_SETTER(ShowPeaks, m_showPeaks, view)
}

#undef CHARTS_SETTER

void FrequencyPlotItem::dataSettingChanged()
{
    invalidateData();
    emit settingsChanged();
}

void FrequencyPlotItem::viewSettingChanged()
{
    invalidateView();
    emit settingsChanged();
}

void FrequencyPlotItem::setAxis(FrequencyAxis *axis)
{
    if (m_axis == axis) {
        return;
    }
    disconnect(m_axisConnection);
    m_axis = axis;
    if (m_axis) {
        m_axisConnection = connect(m_axis, &FrequencyAxis::rangeChanged, this, &FrequencyPlotItem::invalidateView);
    }
    invalidateView();
    emit axesChanged();
}

void FrequencyPlotItem::setValueAxis(ValueAxis *axis)
{
    if (m_valueAxis == axis) {
        return;
    }
    disconnect(m_valueAxisConnection);
    m_valueAxis = axis;
    if (m_valueAxis) {
        m_valueAxisConnection = connect(m_valueAxis, &ValueAxis::rangeChanged, this, &FrequencyPlotItem::invalidateView);
    }
    invalidateView();
    emit axesChanged();
}

Analysis::BandQuantity FrequencyPlotItem::quantity(const Settings &settings)
{
    using Q = Analysis::BandQuantity;
    switch (settings.type) {
    case Magnitude:
        return settings.magnitudeLinear ? Q::MagnitudeLinear : Q::Magnitude;
    case Phase:
        return Q::Phase;
    case Coherence:
        switch (settings.coherenceMode) {
        case CoherenceSquared:
            return Q::CoherenceSquared;
        case CoherenceSnr:
            return Q::CoherenceSnr;
        case CoherenceNormal:
            break;
        }
        return Q::Coherence;
    case GroupDelay:
        return Q::GroupDelay;
    case Rta:
        break;
    }
    return Q::Level;
}

float FrequencyPlotItem::displayScale(const Settings &settings)
{
    // coherence is shown in percent (DESIGN.md §5.2); its SNR form in dB
    if (settings.type == Coherence && settings.coherenceMode != CoherenceSnr) {
        return 100.f;
    }
    return 1.f;
}

void FrequencyPlotItem::readSource(TraceNode &node, const ChartTrace &, const Shared::Source &source)
{
    Settings settings;
    settings.type = m_type;
    settings.coherenceMode = m_coherenceMode;
    settings.magnitudeLinear = m_magnitudeLinear;
    Analysis::BandOptions options;
    options.invert = m_invert;
    Analysis::bandLevels(source, static_cast<unsigned int>(m_pointsPerOctave), quantity(settings), node.bands, options);
}

FrequencyPlotItem::Settings FrequencyPlotItem::settings() const
{
    Settings s;
    s.type = m_type;
    s.pointsPerOctave = m_pointsPerOctave;
    s.coherenceFade = m_coherenceFade;
    s.coherenceThreshold = static_cast<float>(m_coherenceThreshold);
    s.coherenceMode = m_coherenceMode;
    s.magnitudeLinear = m_magnitudeLinear;
    s.invert = m_invert;
    s.phaseRotation = static_cast<float>(m_phaseRotation);
    s.phasePositive = m_phasePositive;
    s.rtaStyle = m_rtaStyle;
    s.rtaSpl = m_rtaSpl;
    s.showPeaks = m_showPeaks;
    return s;
}

void FrequencyPlotItem::buildGeometry(TraceNode &node, const ChartTrace &trace)
{
    const double w = width(), h = height();
    if (!m_axis || !m_valueAxis || !(w > 0) || !(h > 0)) {
        node.upload({}, QSGGeometry::DrawTriangleStrip);
        return;
    }
    const Settings s = settings();
    build(s, node.bands, m_axis->map(w), m_valueAxis->map(h), w, h,
          static_cast<float>(trace.width()), trace.color(), node.strip, node.quads);
    if (s.type == Rta && s.rtaStyle == RtaBars) {
        node.upload(node.quads.vertices(), QSGGeometry::DrawTriangles);
    } else {
        node.upload(node.strip.vertices(), QSGGeometry::DrawTriangleStrip);
    }
}

void FrequencyPlotItem::build(const Settings &s, const std::vector<Analysis::Band> &bands,
                              const LogMap &x, const LinearMap &y, double width, double height,
                              float lineWidth, const QColor &color, StripBuilder &strip, QuadBuilder &quads)
{
    const double margin = lineWidth + 2.0;
    auto outside = [&](double x1, double x2) {
        return x2 < -margin || x1 > width + margin;
    };
    const bool decimate = s.pointsPerOctave == 0;

    if (s.type == Rta) {
        const float offset = s.rtaSpl ? Analysis::SPL_OFFSET : 0.f;
        if (s.rtaStyle == RtaBars) {
            // OSM's bars: a pixel of space on each side, unless that leaves
            // less than a pixel; peaks as a 1 dB bar
            quads.reset(color);
            for (const auto &band : bands) {
                double x1 = x(band.start) + 1, x2 = x(band.end) - 1;
                if (x2 - x1 < 1) {
                    x1 = x(band.start);
                    x2 = x(band.end);
                }
                if (outside(x1, x2)) {
                    continue;
                }
                const auto left = static_cast<float>(x1), right = static_cast<float>(x2);
                quads.addRect(left, static_cast<float>(y(band.value + offset)), right, static_cast<float>(height));
                if (s.showPeaks) {
                    quads.addRect(left, static_cast<float>(y(band.peak + offset + 1)),
                                  right, static_cast<float>(y(band.peak + offset)));
                }
            }
            return;
        }
        strip.reset(lineWidth, color, decimate);
        for (const auto &band : bands) {
            strip.addPoint(static_cast<float>(x(band.centre)), static_cast<float>(y(band.value + offset)));
        }
        strip.finish();
        return;
    }

    strip.reset(lineWidth, color, decimate);
    const float scale = displayScale(s);
    const bool fade = s.coherenceFade && s.type != Coherence;
    const float threshold = s.coherenceThreshold;
    bool open = false;      // the run goes on from the end of the last segment

    if (s.type == Phase) {
        const float rotation = s.phaseRotation * static_cast<float>(M_PI / 180);
        const float low = s.phasePositive ? 0.f : -180.f;
        float lastX = 0, lastDegrees = 0, lastAlpha = 0;
        forEachSplineSegment<Complex>(bands, [rotation](const Analysis::Band &band) {
            return band.phase.rotate(rotation);
        }, [&](float f1, float f2, const Spline<Complex> &value, const Spline<float> &coherence) {
            const double x1 = x(f1), x2 = x(f2);
            if (outside(x1, x2)) {
                if (open) {
                    strip.breakLine();
                    open = false;
                }
                return;
            }
            const int steps = segmentSteps(x2 - x1);
            for (int j = open ? 1 : 0; j <= steps; ++j) {
                const float t = static_cast<float>(j) / static_cast<float>(steps);
                const Complex z = value.at(t);
                const float degrees = wrapDegrees(std::atan2(z.imag, z.real) * static_cast<float>(180 / M_PI), low);
                const float alpha = fade ? coherenceAlpha(coherence.at(t), threshold, COHERENCE_FLOOR) : 1.f;
                const auto px = static_cast<float>(x1 + (x2 - x1) * t);
                if (open && std::abs(degrees - lastDegrees) > 180) {
                    // a wrap: run on past the edge, and come back in from
                    // the other one, instead of a line across the plot
                    const float shift = degrees > lastDegrees ? -360.f : 360.f;
                    strip.addPoint(px, static_cast<float>(y(degrees + shift)), alpha);
                    strip.breakLine();
                    strip.addPoint(lastX, static_cast<float>(y(lastDegrees - shift)), lastAlpha);
                }
                strip.addPoint(px, static_cast<float>(y(degrees)), alpha);
                lastX = px;
                lastDegrees = degrees;
                lastAlpha = alpha;
                open = true;
            }
        });
        strip.finish();
        return;
    }

    forEachSplineSegment<float>(bands, [](const Analysis::Band &band) {
        return band.value;
    }, [&](float f1, float f2, const Spline<float> &value, const Spline<float> &coherence) {
        const double x1 = x(f1), x2 = x(f2);
        if (outside(x1, x2)) {
            if (open) {
                strip.breakLine();
                open = false;
            }
            return;
        }
        const int steps = segmentSteps(x2 - x1);
        for (int j = open ? 1 : 0; j <= steps; ++j) {
            const float t = static_cast<float>(j) / static_cast<float>(steps);
            const float alpha = fade ? coherenceAlpha(coherence.at(t), threshold, COHERENCE_FLOOR) : 1.f;
            strip.addPoint(static_cast<float>(x1 + (x2 - x1) * t), static_cast<float>(y(value.at(t) * scale)), alpha);
        }
        open = true;
    });
    strip.finish();
}

float FrequencyPlotItem::displayValue(const Settings &settings, const std::vector<Analysis::Band> &bands,
                                      double frequency)
{
    constexpr float NaN = std::numeric_limits<float>::quiet_NaN();
    if (settings.type == Rta && settings.rtaStyle == RtaBars) {
        const auto it = std::find_if(bands.cbegin(), bands.cend(), [frequency](const Analysis::Band &band) {
            return band.start <= frequency && frequency < band.end;
        });
        return it == bands.cend() ? NaN : it->value + (settings.rtaSpl ? Analysis::SPL_OFFSET : 0.f);
    }
    if (settings.type != Phase) {
        return ValuesTableModel::valueAt(bands, frequency, settings);
    }
    const auto it = std::find_if(bands.cbegin(), bands.cend(), [frequency](const Analysis::Band &band) {
        return !(band.centre < frequency);
    });
    if (it == bands.cbegin() || it == bands.cend()) {
        return NaN;
    }
    const float rotation = settings.phaseRotation * static_cast<float>(M_PI / 180);
    const Complex a = (it - 1)->phase.rotate(rotation), b = it->phase.rotate(rotation);
    const auto u = static_cast<float>((std::log(frequency) - std::log((it - 1)->centre))
                                      / (std::log(it->centre) - std::log((it - 1)->centre)));
    const Complex z = a + (b - a) * u;
    return wrapDegrees(std::atan2(z.imag, z.real) * static_cast<float>(180 / M_PI),
                       settings.phasePositive ? 0.f : -180.f);
}

ChartTrace *FrequencyPlotItem::traceNear(qreal x, qreal y, qreal tolerance)
{
    const double w = width(), h = height();
    if (!m_axis || !m_valueAxis || !(w > 0) || !(h > 0)) {
        return nullptr;
    }
    const Settings s = settings();
    const double frequency = m_axis->toFrequency(x, w);
    Analysis::BandOptions options;
    options.invert = m_invert;
    ChartTrace *nearest = nullptr;
    qreal best = tolerance;
    for (auto *trace : traces()) {
        const auto &source = trace->source();
        if (!source) {
            continue;
        }
        source->lock();
        Analysis::bandLevels(source, static_cast<unsigned int>(m_pointsPerOctave), quantity(s), m_hitBands, options);
        source->unlock();
        const float value = displayValue(s, m_hitBands, frequency);
        if (std::isnan(value)) {
            continue;
        }
        // traces() is in drawing order, so `<=` prefers the one on top
        const qreal distance = std::abs(m_valueAxis->toPosition(value, h) - y);
        if (distance <= best) {
            best = distance;
            nearest = trace;
        }
    }
    return nearest;
}

} // namespace Charts
