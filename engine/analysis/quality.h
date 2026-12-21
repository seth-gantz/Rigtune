// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ANALYSIS_QUALITY_H
#define ANALYSIS_QUALITY_H

#include <vector>

#include "analysis/bandlevels.h"
#include "shared/source_shared.h"

namespace Analysis {

// The Traces panel's quality badge and Setup's "clear peak" (DESIGN.md
// §5.6, §6.4, D7): a display summary of a transfer function's coherence.
// It changes no measurement value.
//
// meanCoherence() is the mean of the source's 1/3-octave coherence bands
// (bandLevels() with 3 points per octave, OSM's banding) whose centres lie
// from 100 Hz to 10 kHz. NaN if the source has no such band.
//
// The caller holds the source's data lock. `bands` is scratch space; it
// keeps its capacity between calls.
float meanCoherence(const Shared::Source &source, std::vector<Band> &bands);

enum class Quality {
    None,   // no transfer function data
    Poor,   // below 70 %
    Fair,   // 70 % to 90 %
    Good    // 90 % and above
};

constexpr float QUALITY_GOOD = 0.9f;
constexpr float QUALITY_FAIR = 0.7f;   // OSM's coherence threshold
constexpr float QUALITY_LOW_FREQUENCY = 100.f;
constexpr float QUALITY_HIGH_FREQUENCY = 10000.f;

Quality quality(float meanCoherence);

} // namespace Analysis

#endif // ANALYSIS_QUALITY_H
