// SPDX-License-Identifier: GPL-3.0-or-later
#include "chartgeometry.h"

#include <algorithm>
#include <limits>

namespace Charts {

LinearMap::LinearMap(double from, double to, double pxFrom, double pxTo)
{
    const double span = to - from;
    m_scale = span != 0 ? (pxTo - pxFrom) / span : 0;
    m_offset = pxFrom - from * m_scale;
}

LogMap::LogMap(double from, double to, double pxFrom, double pxTo)
    : m_linear(std::log(from), std::log(to), pxFrom, pxTo)
{
}

int segmentSteps(double pixels)
{
    if (!(pixels > 1)) {
        return 1;
    }
    return static_cast<int>(std::min(16.0, std::ceil(pixels)));
}

float coherenceAlpha(float coherence, float threshold, float floor)
{
    if (coherence >= 1.f) {
        return 1.f;
    }
    if (!(coherence >= threshold)) {    // also NaN
        return floor;
    }
    const float k = 1.f / (1.f - threshold);
    const float b = -k * threshold;
    return std::max(floor, std::sqrt(k * coherence + b));
}

float wrapDegrees(float degrees, float low)
{
    float v = std::fmod(degrees - low, 360.f);
    if (v < 0) {
        v += 360.f;
    }
    return low + v;
}

// StripBuilder

void StripBuilder::reset(float width, const QColor &color, bool decimate)
{
    m_points.clear();
    m_vertices.clear();
    m_halfWidth = std::max(width, 0.5f) / 2.f;
    m_rgba[0] = color.redF();
    m_rgba[1] = color.greenF();
    m_rgba[2] = color.blueF();
    m_rgba[3] = color.alphaF();
    m_decimate = decimate;
    m_newRun = true;
    m_column.used = false;
}

void StripBuilder::addPoint(float x, float y, float alpha)
{
    if (std::isnan(x) || std::isnan(y)) {
        breakLine();
        return;
    }
    x = std::clamp(x, -LIMIT, LIMIT);
    y = std::clamp(y, -LIMIT, LIMIT);
    const Point point{x, y, alpha, false};
    if (!m_decimate) {
        push(point);
        return;
    }

    const long index = static_cast<long>(std::floor(x));
    if (m_column.used && index != m_column.index) {
        flushColumn();
    }
    auto &c = m_column;
    if (!c.used) {
        c.used = true;
        c.index = index;
        c.count = 0;
        c.points = {point, point, point, point};
        c.order = {0, 0, 0, 0};
    } else {
        if (y < c.points[1].y) {
            c.points[1] = point;
            c.order[1] = c.count;
        }
        if (y > c.points[2].y) {
            c.points[2] = point;
            c.order[2] = c.count;
        }
        c.points[3] = point;
        c.order[3] = c.count;
    }
    ++c.count;
}

void StripBuilder::flushColumn()
{
    auto &c = m_column;
    if (!c.used) {
        return;
    }
    c.used = false;
    // the up to four kept points, in the order they arrived
    std::array<int, 4> kept = {0, 1, 2, 3};
    std::sort(kept.begin(), kept.end(), [&c](int a, int b) {
        return c.order[a] < c.order[b];
    });
    int last = -1;
    for (int slot : kept) {
        if (c.order[slot] == last) {
            continue;
        }
        last = c.order[slot];
        push(c.points[slot]);
    }
}

void StripBuilder::breakLine()
{
    flushColumn();
    m_newRun = true;
}

void StripBuilder::push(const Point &point)
{
    if (!m_newRun && !m_points.empty()) {
        const auto &previous = m_points.back();
        // a repeated point has no direction
        if (std::abs(previous.x - point.x) < 1e-3f && std::abs(previous.y - point.y) < 1e-3f) {
            return;
        }
    }
    m_points.push_back(point);
    m_points.back().start = m_newRun;
    m_newRun = false;
}

Vertex StripBuilder::vertex(float x, float y, float alpha) const
{
    const float a = std::clamp(alpha, 0.f, 1.f) * m_rgba[3];
    auto byte = [](float v) {
        return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.f, 1.f) * 255.f));
    };
    return {x, y, byte(m_rgba[0] * a), byte(m_rgba[1] * a), byte(m_rgba[2] * a), byte(a)};
}

const std::vector<Vertex> &StripBuilder::finish()
{
    flushColumn();
    m_vertices.clear();
    size_t begin = 0;
    for (size_t i = 1; i <= m_points.size(); ++i) {
        if (i == m_points.size() || m_points[i].start) {
            emitRun(begin, i);
            begin = i;
        }
    }
    return m_vertices;
}

void StripBuilder::emitRun(size_t begin, size_t end)
{
    if (end - begin < 2) {
        return;     // a single point has no direction to draw
    }
    const bool join = !m_vertices.empty();
    if (join) {
        m_vertices.push_back(m_vertices.back());
    }
    auto direction = [this](size_t from, size_t to, float &dx, float &dy) {
        dx = m_points[to].x - m_points[from].x;
        dy = m_points[to].y - m_points[from].y;
        const float length = std::sqrt(dx * dx + dy * dy);
        dx /= length;
        dy /= length;
    };
    for (size_t i = begin; i < end; ++i) {
        float px = 0, py = 0, nx = 0, ny = 0;   // directions in and out
        const bool hasIn = i > begin;
        const bool hasOut = i + 1 < end;
        if (hasIn) {
            direction(i - 1, i, px, py);
        }
        if (hasOut) {
            direction(i, i + 1, nx, ny);
        }
        if (!hasIn) {
            px = nx;
            py = ny;
        }
        if (!hasOut) {
            nx = px;
            ny = py;
        }
        const auto &p = m_points[i];
        if (join && i == begin) {
            m_vertices.push_back(vertex(p.x - py * m_halfWidth, p.y + px * m_halfWidth, p.alpha));
        }
        // the mitre: the normal of the mean direction, lengthened so that
        // each side keeps its width
        float tx = px + nx, ty = py + ny;
        const float length = std::sqrt(tx * tx + ty * ty);
        const float cosine = length > 1e-6f ? (tx * px + ty * py) / length : 0.f;
        if (cosine < 1.f / MITRE_LIMIT) {
            // a sharp turn: a bevel, the end of the segment in and the start
            // of the segment out, instead of a long spike
            m_vertices.push_back(vertex(p.x - py * m_halfWidth, p.y + px * m_halfWidth, p.alpha));
            m_vertices.push_back(vertex(p.x + py * m_halfWidth, p.y - px * m_halfWidth, p.alpha));
            m_vertices.push_back(vertex(p.x - ny * m_halfWidth, p.y + nx * m_halfWidth, p.alpha));
            m_vertices.push_back(vertex(p.x + ny * m_halfWidth, p.y - nx * m_halfWidth, p.alpha));
            continue;
        }
        tx /= length;
        ty /= length;
        const float scale = m_halfWidth / cosine;
        const float ox = -ty * scale, oy = tx * scale;
        m_vertices.push_back(vertex(p.x + ox, p.y + oy, p.alpha));
        m_vertices.push_back(vertex(p.x - ox, p.y - oy, p.alpha));
    }
}

// QuadBuilder

void QuadBuilder::reset(const QColor &color)
{
    m_vertices.clear();
    const float a = color.alphaF();
    auto byte = [](float v) {
        return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.f, 1.f) * 255.f));
    };
    m_color = {0, 0, byte(color.redF() * a), byte(color.greenF() * a), byte(color.blueF() * a), byte(a)};
}

void QuadBuilder::addRect(float x1, float y1, float x2, float y2)
{
    if (std::isnan(x1) || std::isnan(y1) || std::isnan(x2) || std::isnan(y2)) {
        return;
    }
    const float l = StripBuilder::LIMIT;
    x1 = std::clamp(x1, -l, l);
    x2 = std::clamp(x2, -l, l);
    y1 = std::clamp(y1, -l, l);
    y2 = std::clamp(y2, -l, l);
    auto corner = [this](float x, float y) {
        Vertex v = m_color;
        v.x = x;
        v.y = y;
        m_vertices.push_back(v);
    };
    corner(x1, y1);
    corner(x2, y1);
    corner(x1, y2);
    corner(x1, y2);
    corner(x2, y1);
    corner(x2, y2);
}

void copyPadded(const std::vector<Vertex> &source, Vertex *target, size_t capacity)
{
    const size_t n = std::min(source.size(), capacity);
    std::copy_n(source.data(), n, target);
    const Vertex fill = n ? source[n - 1] : Vertex{0, 0, 0, 0, 0, 0};
    std::fill(target + n, target + capacity, fill);
}

size_t grownCapacity(size_t current, size_t needed)
{
    if (needed <= current) {
        return current;
    }
    return std::max(needed, current + current / 2);
}

double niceStep(double minimumStep, const std::vector<double> &fixedSteps)
{
    if (!(minimumStep > 0) || std::isinf(minimumStep)) {
        return 1;
    }
    if (!fixedSteps.empty()) {
        for (double step : fixedSteps) {
            if (step >= minimumStep) {
                return step;
            }
        }
        return fixedSteps.back() * std::ceil(minimumStep / fixedSteps.back());
    }
    const double power = std::pow(10.0, std::floor(std::log10(minimumStep)));
    for (double m : {1.0, 2.0, 5.0, 10.0}) {
        if (m * power >= minimumStep * (1 - 1e-9)) {
            return m * power;
        }
    }
    return 10 * power;
}

void linearTicks(double min, double max, double step, std::vector<double> &ticks)
{
    ticks.clear();
    if (!(step > 0) || !(max > min)) {
        return;
    }
    const double first = std::ceil(min / step - 1e-9);
    const double last = std::floor(max / step + 1e-9);
    if (last - first > 1000) {
        return;
    }
    for (double k = first; k <= last; ++k) {
        const double v = k * step;
        ticks.push_back(std::abs(v) < step * 1e-9 ? 0 : v);
    }
}

QString formatNumber(double value, int decimals)
{
    QString text = QString::number(value, 'f', decimals);
    if (text.startsWith(u'-')) {
        const bool zero = std::all_of(text.cbegin() + 1, text.cend(), [](QChar c) {
            return c == u'0' || c == u'.';
        });
        if (zero) {
            text.remove(0, 1);
        } else {
            text[0] = QChar(0x2212);
        }
    }
    return text;
}

void logTicks(double min, double max, int level, std::vector<double> &ticks)
{
    ticks.clear();
    if (!(min > 0) || !(max > min)) {
        return;
    }
    static const std::vector<double> levels[] = {
        {1, 2, 5},
        {1, 2, 3, 4, 5, 6, 7, 8, 9},
        {1, 1.5, 2, 2.5, 3, 3.5, 4, 4.5, 5, 5.5, 6, 6.5, 7, 7.5, 8, 8.5, 9, 9.5},
    };
    const auto &mantissas = levels[std::clamp(level, 0, 2)];
    for (double decade = std::pow(10.0, std::floor(std::log10(min))); decade <= max; decade *= 10) {
        for (double m : mantissas) {
            const double v = m * decade;
            if (v >= min * (1 - 1e-9) && v <= max * (1 + 1e-9)) {
                ticks.push_back(v);
            }
        }
    }
}

} // namespace Charts
