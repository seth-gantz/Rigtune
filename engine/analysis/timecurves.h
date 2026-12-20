// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ANALYSIS_TIMECURVES_H
#define ANALYSIS_TIMECURVES_H

#include <vector>

#include "shared/source_shared.h"

// The impulse and step response curves the time plots draw. OSM computed
// them inside its renderers (src/chart/opengl/impulseseriesrenderer.cpp and
// stepseriesrenderer.cpp on tests-ci); these functions use the same
// expressions in the same float arithmetic, so a plot shows what OSM
// showed. Drawing (decimation, line widths) is the chart's job.
namespace Analysis {

struct TimePoint {
    float time = 0;     // ms
    float value = 0;
};

enum class ImpulseScale {
    Linear,     // impulse / max - dc
    Log         // 10 log10((impulse / max - dc)^2), dB
};

// One point per sample of the source's impulse response. With `normalized`,
// max is the largest |impulse| (OSM's "normalize"), otherwise 1. dc is the
// mean of the first and the last sample, over max.
//
// The caller holds the source's data lock. `points` keeps its capacity.
void impulseCurve(const Shared::Source &source, ImpulseScale scale, bool normalized,
                  std::vector<TimePoint> &points);

// The step response: the running sum of (impulse - dcOffset) for samples
// 1 to N-2, where dcOffset is the sum of samples 1 to N/4-1 over N/4. OSM
// shifts the curve so that it reads 0 at the last sample before `zeroMs`
// (the plot's "zero" setting, 0 ms by default); so does this.
//
// The caller holds the source's data lock. `points` keeps its capacity.
void stepCurve(const Shared::Source &source, float zeroMs, std::vector<TimePoint> &points);

} // namespace Analysis

#endif // ANALYSIS_TIMECURVES_H
