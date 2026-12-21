// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ANALYSIS_LEVELS_H
#define ANALYSIS_LEVELS_H

#include <limits>
#include <QString>

#include "math/leq.h"
#include "math/meter.h"
#include "math/weighting.h"

namespace Abstract {
class Source;
}

// The values the SPL meters show (ARCHITECTURE T20). OSM computed them in
// its chart code (src/chart/meterplot.cpp on tests-ci); these functions use
// the same expressions, in the same float and double arithmetic. Formatting
// ("94.1", "0.8 %", "‰") belongs to the view model.
namespace Analysis {

enum class LevelQuantity {
    RMS,    // level of the chosen curve and time, dB
    Peak,   // peak of the chosen curve and time, dB
    Crest,  // peak - RMS, dB
    THDN,   // THD+N, percent
    Leq,    // equivalent level over a window, dB SPL (LeqMeter)
    Gain,   // measurement - reference, dB
    Delay   // estimated delay, ms (Measurement only)
};

enum class LevelScale {
    dBFS,
    SPL     // dBFS + SPL_OFFSET
};

// OSM's fixed dBFS to dB SPL offset: 0 dBFS reads as 140 dB SPL.
constexpr float SPL_OFFSET = 140;

struct LevelSelection {
    LevelQuantity quantity = LevelQuantity::RMS;
    Weighting::Curve curve = Weighting::A;
    Meter::Time time = Meter::Slow;
    LevelScale scale = LevelScale::SPL;
};

// The current value of every quantity but Leq, which needs history
// (LeqMeter). NaN when the quantity does not apply: Leq here, or Delay for
// a source that is not a Measurement. The scale applies to RMS and Peak
// only, as in OSM.
float currentLevel(const Abstract::Source &source, const LevelSelection &selection);

// THD+N in percent from the Z-weighted slow level and the reference level.
float thdnPercent(float level, float referenceLevel);

// An estimated delay in samples, in milliseconds.
float delayMilliseconds(long samples, unsigned int sampleRate);

// Leq: OSM adds the source's Fast level of the chosen curve once a second,
// and shows the result in dB SPL whatever the scale.
//
// Not copyable or movable: math::Leq's integration tree points into its
// own storage, so a copy would point into the original's.
class LeqMeter
{
public:
    LeqMeter() = default;
    LeqMeter(const LeqMeter &) = delete;
    LeqMeter &operator=(const LeqMeter &) = delete;

    void setCurve(Weighting::Curve curve);
    Weighting::Curve curve() const;
    void setTime(const QString &timeName);   // a name from math::Leq::availableTimes()
    QString timeName() const;

    // Call once a second while the source is active.
    void addSecond(const Abstract::Source &source);
    float value() const;

private:
    math::Leq m_leq;
    Weighting::Curve m_curve = Weighting::A;
};

// Peak hold: the largest value since the last reset. OSM applies it to the
// dB quantities (RMS, Peak, Crest, Leq, Gain), not to THD+N or Delay.
class PeakHold
{
public:
    float apply(float value);
    void reset();

private:
    float m_peak = -std::numeric_limits<float>::infinity();
};

} // namespace Analysis

#endif // ANALYSIS_LEVELS_H
