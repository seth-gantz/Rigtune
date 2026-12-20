// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_CHARTGEOMETRY_H
#define CHARTS_CHARTGEOMETRY_H

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <QColor>
#include <QString>

#include "analysis/bandlevels.h"

// The geometry of the chart items (docs/ARCHITECTURE.md §5): pure functions
// and builders with no Qt Quick types, so that tests can check them without
// a window. The items copy the vertices into their scene-graph nodes.
//
// Every builder keeps its buffers between calls: once they have grown to
// the largest size a plot needs, building allocates nothing (tests/
// tst_chartgeometry checks this with a counting allocator).
namespace Charts {

// The layout of QSGGeometry::ColoredPoint2D: position, then a premultiplied
// RGBA colour (QSGVertexColorMaterial expects premultiplied alpha).
struct Vertex {
    float x;
    float y;
    std::uint8_t r;
    std::uint8_t g;
    std::uint8_t b;
    std::uint8_t a;
};

// value -> pixel along one axis: px = offset + value * scale.
class LinearMap
{
public:
    LinearMap() = default;
    // `from` maps to `pxFrom` and `to` to `pxTo` (pxTo < pxFrom for a Y axis).
    LinearMap(double from, double to, double pxFrom, double pxTo);

    double operator()(double value) const
    {
        return m_offset + value * m_scale;
    }
    double inverse(double px) const
    {
        return (px - m_offset) / m_scale;
    }

private:
    double m_offset = 0;
    double m_scale = 1;
};

// frequency -> pixel on a logarithmic axis.
class LogMap
{
public:
    LogMap() = default;
    LogMap(double from, double to, double pxFrom, double pxTo);

    double operator()(double frequency) const
    {
        return m_linear(std::log(frequency));
    }
    double inverse(double px) const
    {
        return std::exp(m_linear.inverse(px));
    }

private:
    LinearMap m_linear;
};

// OSM's uniform cubic B-spline (Chart::FrequencyBasedSeriesHelper::
// iterateForSpline in engine/analysis/bands.h): the curve between the
// centres of bands 1 and 2 of four neighbouring bands, as a cubic in
// t = 0..1, where t runs linearly in log frequency (the old shaders
// evaluated it per screen pixel).
template<typename T>
struct Spline {
    T a[4];

    T at(float t) const
    {
        return a[0] + a[1] * t + a[2] * t * t + a[3] * t * t * t;
    }
};

// The coefficients, with OSM's expressions and order of operations.
template<typename T>
Spline<T> splineThrough(const T p[4])
{
    Spline<T> s;
    s.a[0] = (p[0]      + p[1] * 4 + p[2]) / 6;
    s.a[1] = (p[0] * -1 +            p[2]) / 2;
    s.a[2] = (p[0]      - p[1] * 2 + p[2]) / 2;
    s.a[3] = (p[0] * -1 + p[1] * 3 - p[2] * 3 + p[3]) / 6;
    return s;
}

// Calls segment(f1, f2, valueSpline, coherenceSpline) for each segment OSM
// draws through `bands`, in frequency order. f1 and f2 are band centres.
//
// OSM's end treatment is kept: nothing is drawn below the centre of band 1,
// and the last segment, from band N-2 to band N-1, uses a phantom point
// extrapolated at t = 2 of the segment before it. Fewer than four bands draw
// nothing, as in OSM.
//
// `valueOf(band)` gives the value the spline runs through (float, or
// Complex for phase); the coherence spline runs through band.coherence.
template<typename T, typename ValueOf, typename Segment>
void forEachSplineSegment(const std::vector<Analysis::Band> &bands, ValueOf valueOf, Segment segment)
{
    if (bands.size() < 4) {
        return;
    }
    T p[4];
    float c[4];
    Spline<T> value;
    Spline<float> coherence;
    for (size_t k = 3; k < bands.size(); ++k) {
        for (size_t j = 0; j < 4; ++j) {
            p[j] = valueOf(bands[k - 3 + j]);
            c[j] = bands[k - 3 + j].coherence;
        }
        value = splineThrough(p);
        coherence = splineThrough(c);
        segment(bands[k - 2].centre, bands[k - 1].centre, value, coherence);
    }
    const size_t last = bands.size() - 1;
    T q[4] = {p[1], p[2], p[3], value.a[0] + value.a[1] * 2 + value.a[2] * 4 + value.a[3] * 8};
    float d[4] = {c[1], c[2], c[3],
                  coherence.a[0] + coherence.a[1] * 2 + coherence.a[2] * 4 + coherence.a[3] * 8
                 };
    segment(bands[last - 1].centre, bands[last].centre, splineThrough(q), splineThrough(d));
}

// How many straight pieces draw a spline segment `pixels` wide: one per
// pixel, at most 16 (the old geometry shader's limit), at least one.
int segmentSteps(double pixels);

// The coherence fade of the magnitude and phase plots (DESIGN.md §9.4):
// OSM's alpha, sqrt((c - threshold) / (1 - threshold)), full at c >= 1,
// with a floor so that faded parts stay visible. OSM's floor was 0.
float coherenceAlpha(float coherence, float threshold, float floor);

// Wraps an angle in degrees into [low, low + 360).
float wrapDegrees(float degrees, float low);

// Builds a polyline as one triangle strip of the given width, with mitred
// joins; a turn sharper than 120 degrees (where the mitre would be longer
// than MITRE_LIMIT half widths) gets a bevel instead: the strip ends the
// segment in and starts the segment out at the same point. Separate runs
// are joined by degenerate triangles, so the whole trace is one draw call.
//
// With decimation on, points that fall in the same pixel column are reduced
// to the first, lowest, highest and last of them, in their order: a trace
// with many points per pixel (smoothing Off, a long impulse) keeps its
// envelope without drawing every point.
class StripBuilder
{
public:
    // Starts a new trace; keeps the buffers.
    void reset(float width, const QColor &color, bool decimate = false);

    // A NaN y ends the current run. Infinite and very large values are
    // clamped to +-LIMIT pixels.
    void addPoint(float x, float y, float alpha = 1.f);
    void breakLine();

    // Turns the points into vertices. The result stays valid until the next
    // reset().
    const std::vector<Vertex> &finish();
    const std::vector<Vertex> &vertices() const
    {
        return m_vertices;
    }

    struct Point {
        float x;
        float y;
        float alpha;
        bool start;     // first point of a run
    };
    // the points, after decimation, as finish() draws them
    const std::vector<Point> &points() const
    {
        return m_points;
    }

    static constexpr float LIMIT = 1.e5f;
    static constexpr float MITRE_LIMIT = 2.f;

private:
    void push(const Point &point);
    void flushColumn();
    void emitRun(size_t begin, size_t end);
    Vertex vertex(float x, float y, float alpha) const;

    std::vector<Point> m_points;
    std::vector<Vertex> m_vertices;
    float m_halfWidth = 1.f;
    float m_rgba[4] = {0, 0, 0, 1};
    bool m_decimate = false;
    bool m_newRun = true;

    // decimation: the points of the current pixel column
    struct Column {
        bool used = false;
        long index = 0;
        std::array<Point, 4> points{};  // first, lowest, highest, last
        std::array<int, 4> order{};     // arrival order of each
        int count = 0;
    } m_column;
};

// Filled rectangles as triangles (6 vertices each), for RTA bars.
class QuadBuilder
{
public:
    void reset(const QColor &color);
    // Corners in pixels, in any order.
    void addRect(float x1, float y1, float x2, float y2);
    const std::vector<Vertex> &vertices() const
    {
        return m_vertices;
    }

private:
    std::vector<Vertex> m_vertices;
    Vertex m_color{};
};

// Copies `source` into `target`, which has `capacity` vertices: the unused
// end repeats the last vertex, so that it draws nothing (degenerate
// triangles). Lets a node keep one vertex buffer of fixed size instead of
// reallocating it whenever the vertex count changes.
void copyPadded(const std::vector<Vertex> &source, Vertex *target, size_t capacity);

// The capacity to allocate for `needed` vertices when the current one is
// `current`: grows by at least half, never shrinks.
size_t grownCapacity(size_t current, size_t needed);

// "Nice" tick values for a linear axis between min and max, `step` apart,
// where step is 1, 2 or 5 times a power of ten and at least `minimumStep`.
// A non-zero `fixedSteps` list replaces 1-2-5 (phase uses 15, 30, 45, 90,
// 180 degrees).
double niceStep(double minimumStep, const std::vector<double> &fixedSteps = {});
void linearTicks(double min, double max, double step, std::vector<double> &ticks);

// Ticks of a logarithmic frequency axis between min and max. `level` 0
// gives 1, 2 and 5 per decade, 1 gives 1 to 9, 2 gives halves (1, 1.5, ...
// 9.5); labels use the densest level that leaves room for them, the grid
// draws level 1.
void logTicks(double min, double max, int level, std::vector<double> &ticks);

// A value for a label or a table: `decimals` places, negatives with the
// minus sign (U+2212, as DESIGN.md writes them), and no sign on a value
// that rounds to zero ("0.0", not "-0.0").
QString formatNumber(double value, int decimals);

} // namespace Charts

#endif // CHARTS_CHARTGEOMETRY_H
