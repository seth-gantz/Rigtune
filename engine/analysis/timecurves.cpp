// SPDX-License-Identifier: GPL-3.0-or-later
#include "timecurves.h"

#include <algorithm>
#include <cmath>

#include "abstract/source.h"

namespace Analysis {

void impulseCurve(const Shared::Source &source, ImpulseScale scale, bool normalized,
                  std::vector<TimePoint> &points)
{
    points.clear();
    if (!source || !source->timeDomainSize()) {
        return;
    }
    const auto size = source->timeDomainSize();

    float max = 0;
    if (normalized) {
        for (unsigned int i = 0; i < size; ++i) {
            max = std::max(max, std::abs(source->impulseValue(i)));
        }
    } else {
        max = 1;
    }
    float dc = (source->impulseValue(0) + source->impulseValue(size - 1)) / 2;
    dc /= max;

    points.resize(size);
    for (unsigned int i = 0; i < size; ++i) {
        float value = 0;
        switch (scale) {
        case ImpulseScale::Linear:
            value = source->impulseValue(i) / max - dc;
            break;
        case ImpulseScale::Log:
            value = 10 * std::log10(std::pow(source->impulseValue(i) / max - dc, 2));
            break;
        }
        points[i] = {source->impulseTime(i), value};
    }
}

void stepCurve(const Shared::Source &source, float zeroMs, std::vector<TimePoint> &points)
{
    points.clear();
    if (!source || source->timeDomainSize() < 3) {
        return;
    }
    const auto size = source->timeDomainSize();

    float res = 0.f;
    float offsetValue = 0;
    float dcOffset = 0;
    for (unsigned int i = 1; i < size / 4; ++i) {
        dcOffset += source->impulseValue(i);
    }
    dcOffset /= size / 4.0;

    points.resize(size - 2);
    for (unsigned int i = 1; i < size - 1; ++i) {
        res += source->impulseValue(i) - dcOffset;
        points[i - 1] = {source->impulseTime(i), res};
        if (source->impulseTime(i) < zeroMs) {
            offsetValue = res;
        }
    }
    // OSM moved the curve with the view matrix (translate by -offsetValue).
    for (auto &point : points) {
        point.value -= offsetValue;
    }
}

} // namespace Analysis
