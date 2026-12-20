// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ANALYSIS_BANDLEVELS_H
#define ANALYSIS_BANDLEVELS_H

#include <vector>

#include "math/complex.h"
#include "shared/source_shared.h"

// The value of each fractional-octave band of a source, for the frequency
// plots (ARCHITECTURE T19, DESIGN D24). OSM computed these inside each
// renderer (src/chart/opengl/*seriesrenderer.cpp on tests-ci); the
// expressions here are the same, per bin and per band, so a plot shows what
// OSM showed. The banding itself is Chart::FrequencyBasedSeriesHelper::
// iterate() (bands.h): which bins form a band, and the band edges.
//
// Drawing (the spline through the band values, the coherence fade) is the
// chart's job, not this function's.
namespace Analysis {

enum class BandQuantity {
    Magnitude,          // mean of magnitude(i), dB
    MagnitudeLinear,    // mean of |magnitudeRaw(i)|, as a ratio
    Phase,              // `phase`: sum of phase(i) / count; `value`: its arg, radians
    Coherence,          // mean of coherence(i)
    CoherenceSquared,   // mean of coherence(i)^2
    CoherenceSnr,       // mean of 10 log10(c^2 / (1 - c^2)), dB
    GroupDelay,         // ms, from the band means of the unwrapped phase (below)
    Level               // RTA: 10 log10(mean of module(i)^2), dB (#134); `peak`
};

struct Band {
    float start = 0;        // Hz, as iterate() reports the band
    float end = 0;          // Hz
    float centre = 0;       // (start + end) / 2: where OSM draws the band
    float value = 0;        // the quantity, see BandQuantity
    float coherence = 0;    // mean of coherence(i), for the fade
    float peak = 0;         // Level: 10 log10(max of peakSquared(i)), dB
    Complex phase;          // Phase: the mean phase vector
    unsigned int count = 0; // bins in the band
};

struct BandOptions {
    // Magnitude: the negated dB value; MagnitudeLinear: the mean of
    // |magnitudeRaw(i)|^-1. OSM's "invert" setting of the magnitude plot.
    bool invert = false;
};

// Fills `bands` with one entry per band of `source`, in frequency order.
// `pointsPerOctave` 0 means every bin is its own band (smoothing "Off").
//
// The caller holds the source's data lock (source->lock()) for the call.
// `bands` keeps its capacity: once it has grown to the largest band count,
// a call allocates nothing.
//
// GroupDelay keeps OSM's expression: the phase is unwrapped bin by bin, each
// band takes the mean of its bins, and band k reads
//   -(mean[k] - mean[k-1]) / (f_last[k] - f_last[k-1]) * 500 / pi   ms,
// where f_last is the frequency of a band's last bin, and mean[-1] and
// f_last[-1] are 0: the first band reads its mean phase over f_last[0]
// (tests/README.md U14, U15).
void bandLevels(const Shared::Source &source, unsigned int pointsPerOctave,
                BandQuantity quantity, std::vector<Band> &bands,
                const BandOptions &options = {});

} // namespace Analysis

#endif // ANALYSIS_BANDLEVELS_H
