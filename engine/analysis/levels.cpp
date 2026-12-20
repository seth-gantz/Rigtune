// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/levels.h"

#include <cmath>

#include "abstract/source.h"
#include "source/measurement.h"

namespace Analysis {

float currentLevel(const Abstract::Source &source, const LevelSelection &selection)
{
    const float offset = (selection.scale == LevelScale::SPL ? SPL_OFFSET : 0);
    switch (selection.quantity) {
    case LevelQuantity::RMS:
        return offset + source.level(selection.curve, selection.time);
    case LevelQuantity::Peak:
        return offset + source.peak(selection.curve, selection.time);
    case LevelQuantity::Crest:
        return source.peak(selection.curve, selection.time) - source.level(selection.curve, selection.time);
    case LevelQuantity::Gain:
        return source.level(Weighting::Z, Meter::Slow) - source.referenceLevel();
    case LevelQuantity::THDN:
        return thdnPercent(source.level(Weighting::Z, Meter::Slow), source.referenceLevel());
    case LevelQuantity::Delay:
        if (auto measurement = dynamic_cast<const Measurement *>(&source)) {
            return delayMilliseconds(measurement->estimatedDelta(), measurement->sampleRate());
        }
        return std::numeric_limits<float>::quiet_NaN();
    case LevelQuantity::Leq:
        break;
    }
    return std::numeric_limits<float>::quiet_NaN();
}

float thdnPercent(float level, float referenceLevel)
{
    // As OSM: std::pow(int, float) computes in double; the result is
    // stored as float.
    float value = level - referenceLevel;
    value = 100 * std::pow(10, value / 20);
    return value;
}

float delayMilliseconds(long samples, unsigned int sampleRate)
{
    return samples * 1000.f / sampleRate;
}

void LeqMeter::setCurve(Weighting::Curve curve)
{
    m_curve = curve;
}

Weighting::Curve LeqMeter::curve() const
{
    return m_curve;
}

void LeqMeter::setTime(const QString &timeName)
{
    m_leq.setTime(timeName);
}

QString LeqMeter::timeName() const
{
    return m_leq.timeName();
}

void LeqMeter::addSecond(const Abstract::Source &source)
{
    m_leq.addOneSecondValue(source.level(m_curve, Meter::Time::Fast));
}

float LeqMeter::value() const
{
    return m_leq.value() + SPL_OFFSET;
}

float PeakHold::apply(float value)
{
    m_peak = std::max(m_peak, value);
    return m_peak;
}

void PeakHold::reset()
{
    m_peak = -std::numeric_limits<float>::infinity();
}

} // namespace Analysis
