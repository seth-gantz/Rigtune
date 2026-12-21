// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/quality.h"

#include <cmath>
#include <limits>

namespace Analysis {

float meanCoherence(const Shared::Source &source, std::vector<Band> &bands)
{
    if (!source) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    bandLevels(source, 3, BandQuantity::Coherence, bands);
    double sum = 0;
    unsigned int count = 0;
    for (const auto &band : bands) {
        if (band.centre >= QUALITY_LOW_FREQUENCY && band.centre <= QUALITY_HIGH_FREQUENCY) {
            sum += band.value;
            ++count;
        }
    }
    return count ? static_cast<float>(sum / count) : std::numeric_limits<float>::quiet_NaN();
}

Quality quality(float meanCoherence)
{
    if (!std::isfinite(meanCoherence)) {
        return Quality::None;
    }
    if (meanCoherence >= QUALITY_GOOD) {
        return Quality::Good;
    }
    return meanCoherence >= QUALITY_FAIR ? Quality::Fair : Quality::Poor;
}

} // namespace Analysis
