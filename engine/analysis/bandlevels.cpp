// SPDX-License-Identifier: GPL-3.0-or-later
#include "bandlevels.h"

#include <algorithm>
#include <cmath>

#include "abstract/source.h"
#include "analysis/bands.h"

namespace Analysis {

namespace {

// iterate() is a protected member of the helper the old renderers derived
// from; this gives it a source.
class BandIterator : public Chart::FrequencyBasedSeriesHelper
{
public:
    explicit BandIterator(const Shared::Source &source) : m_source(source) {}
    using Chart::FrequencyBasedSeriesHelper::iterate;

protected:
    const Shared::Source &source() const override
    {
        return m_source;
    }

private:
    const Shared::Source &m_source;
};

// The running sums of one call. The callbacks capture only a pointer to
// this, so std::function stores them without allocating.
struct Accumulator {
    const Abstract::Source *source;
    BandQuantity quantity;
    BandOptions options;
    std::vector<Band> *bands;

    float value = 0;
    Complex phase;
    float coherence = 0;
    float peak = 0;

    // GroupDelay, as in OSM's GroupDelaySeriesRenderer: kept across bands.
    int periods = 0;
    float lastValue = 0;
    float lastSegmentValue = 0;
    float f1 = 0;
    float f2 = 0;

    void accumulate(unsigned int i)
    {
        coherence += source->coherence(i);
        switch (quantity) {
        case BandQuantity::Magnitude:
            value += (options.invert ? -1 : 1) * source->magnitude(i);
            break;
        case BandQuantity::MagnitudeLinear:
            value += std::abs(std::pow(source->magnitudeRaw(i), options.invert ? -1 : 1));
            break;
        case BandQuantity::Phase:
            phase += source->phase(i);
            break;
        case BandQuantity::Coherence:
            value += source->coherence(i);
            break;
        case BandQuantity::CoherenceSquared:
            value += powf(source->coherence(i), 2);
            break;
        case BandQuantity::CoherenceSnr: {
            auto squared = powf(source->coherence(i), 2);
            value += 10.f * log10f(squared / (1 - squared));
            break;
        }
        case BandQuantity::GroupDelay: {
            auto v = source->phase(i).arg() + periods * 2.0 * M_PI;
            if (std::abs(lastValue - v) > M_PI) {
                periods += (lastValue - v) > 0 ? 1 : -1;
                v = source->phase(i).arg() + periods * 2.0 * M_PI;
            }
            value += v;
            lastValue = v;
            f2 = source->frequency(i);
            break;
        }
        case BandQuantity::Level:
            if (i == 0) {
                return;
            }
            value += source->module(i) * source->module(i);
            peak = std::max(peak, source->peakSquared(i));
            break;
        }
    }

    void collected(float start, float end, unsigned int count)
    {
        Band band;
        band.start = start;
        band.end = end;
        band.centre = (start + end) / 2.f;
        band.count = count;
        band.coherence = coherence / count;

        switch (quantity) {
        case BandQuantity::Magnitude:
        case BandQuantity::MagnitudeLinear:
        case BandQuantity::Coherence:
        case BandQuantity::CoherenceSquared:
        case BandQuantity::CoherenceSnr:
            band.value = value / count;
            break;
        case BandQuantity::Phase:
            band.phase = phase / count;
            band.value = band.phase.arg();
            break;
        case BandQuantity::GroupDelay: {
            float v = value / count - lastSegmentValue;
            lastSegmentValue = value / count;
            v /= (f2 - f1);
            f1 = f2;
            band.value = -v * (500.f / static_cast<float>(M_PI));
            break;
        }
        case BandQuantity::Level:
            band.value = 10 * log10f(value / count);
            band.peak = 10 * log10f(peak);
            break;
        }
        bands->push_back(band);

        value = 0;
        phase = 0;
        coherence = 0;
        peak = 0;
    }
};

} // namespace

void bandLevels(const Shared::Source &source, unsigned int pointsPerOctave,
                BandQuantity quantity, std::vector<Band> &bands,
                const BandOptions &options)
{
    bands.clear();
    if (!source) {
        return;
    }

    Accumulator state;
    state.source = source.get();
    state.quantity = quantity;
    state.options = options;
    state.bands = &bands;

    auto *pointer = &state;
    BandIterator iterator(source);
    iterator.iterate(pointsPerOctave,
    [pointer](const unsigned int &i) {
        pointer->accumulate(i);
    },
    [pointer](const float &start, const float &end, const unsigned int &count) {
        pointer->collected(start, end, count);
    });
}

} // namespace Analysis
