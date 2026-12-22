// SPDX-License-Identifier: GPL-3.0-or-later
#include "spectrogramitem.h"

#include <algorithm>
#include <cmath>

#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QVarLengthArray>
#include <rhi/qrhi.h>

#include "abstract/source.h"
#include "chartstats.h"
#include "inferno.h"
#include "source/measurement.h"

namespace Charts {

QRgb infernoColor(float t)
{
    const int i = static_cast<int>(std::lround(std::clamp(std::isnan(t) ? 0.f : t, 0.f, 1.f) * 255.f));
    auto byte = [](float v) {
        return static_cast<int>(std::lround(v * 255.f));
    };
    return qRgba(byte(INFERNO[i][0]), byte(INFERNO[i][1]), byte(INFERNO[i][2]), 255);
}

void spectrogramRow(const std::vector<Analysis::Band> &bands, double lowest, double highest,
                    float minDb, float maxDb, uchar *rgba, int columns)
{
    auto set = [rgba](int c, QRgb color) {
        uchar *p = rgba + 4 * c;
        p[0] = static_cast<uchar>(qRed(color));
        p[1] = static_cast<uchar>(qGreen(color));
        p[2] = static_cast<uchar>(qBlue(color));
        p[3] = static_cast<uchar>(qAlpha(color));
    };
    const double lo = std::log(lowest), span = std::log(highest) - lo;
    const float range = maxDb - minDb;
    size_t k = 0;   // the band at or above the column
    for (int c = 0; c < columns; ++c) {
        const double f = std::exp(lo + span * (c + 0.5) / columns);
        while (k < bands.size() && bands[k].centre < f) {
            ++k;
        }
        if (bands.empty() || k == 0 || k == bands.size()) {
            // below the first band centre or above the last: no data
            set(c, qRgba(0, 0, 0, 0));
            continue;
        }
        const auto &a = bands[k - 1], &b = bands[k];
        const double t = (std::log(f) - std::log(a.centre)) / (std::log(b.centre) - std::log(a.centre));
        const auto level = static_cast<float>(a.value + (b.value - a.value) * t);
        set(c, infernoColor((level - minDb) / range));
    }
}

// RowTexture

RowTexture::RowTexture(int columns, int rows)
    : m_image(columns, rows, QImage::Format_RGBA8888_Premultiplied), m_dirty(static_cast<size_t>(rows), 0)
{
    m_image.fill(Qt::transparent);
}

RowTexture::~RowTexture()
{
    if (m_texture) {
        m_texture->deleteLater();
    }
}

void RowTexture::markRowDirty(int row)
{
    m_dirty[static_cast<size_t>(row)] = 1;
}

qint64 RowTexture::comparisonKey() const
{
    return static_cast<qint64>(reinterpret_cast<quintptr>(this));
}

QRhiTexture *RowTexture::rhiTexture() const
{
    return m_texture;
}

QSize RowTexture::textureSize() const
{
    return m_image.size();
}

bool RowTexture::hasAlphaChannel() const
{
    return true;
}

bool RowTexture::hasMipmaps() const
{
    return false;
}

void RowTexture::commitTextureOperations(QRhi *rhi, QRhiResourceUpdateBatch *resourceUpdates)
{
    if (!m_texture) {
        m_texture = rhi->newTexture(QRhiTexture::RGBA8, m_image.size());
        if (!m_texture->create()) {
            delete m_texture;
            m_texture = nullptr;
            return;
        }
        m_allDirty = true;
    }
    if (m_allDirty) {
        resourceUpdates->uploadTexture(m_texture, m_image);
        m_allDirty = false;
        std::fill(m_dirty.begin(), m_dirty.end(), 0);
        return;
    }
    // runs of changed rows, one upload entry each
    QVarLengthArray<QRhiTextureUploadEntry, 4> entries;
    const int rows = m_image.height();
    for (int r = 0; r < rows;) {
        if (!m_dirty[static_cast<size_t>(r)]) {
            ++r;
            continue;
        }
        int end = r;
        while (end < rows && m_dirty[static_cast<size_t>(end)]) {
            m_dirty[static_cast<size_t>(end)] = 0;
            ++end;
        }
        QRhiTextureSubresourceUploadDescription description(m_image);
        description.setSourceTopLeft(QPoint(0, r));
        description.setSourceSize(QSize(m_image.width(), end - r));
        description.setDestinationTopLeft(QPoint(0, r));
        entries.append(QRhiTextureUploadEntry(0, 0, description));
        r = end;
    }
    if (!entries.isEmpty()) {
        QRhiTextureUploadDescription description;
        description.setEntries(entries.cbegin(), entries.cend());
        resourceUpdates->uploadTexture(m_texture, description);
    }
}

// SpectrogramItem

SpectrogramItem::SpectrogramItem(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setClip(true);
}

qreal SpectrogramItem::rowInterval() const
{
    return Measurement::TIMER_INTERVAL / 1000.0;
}

void SpectrogramItem::setTrace(ChartTrace *trace)
{
    if (m_trace == trace) {
        return;
    }
    for (const auto &c : std::as_const(m_connections)) {
        disconnect(c);
    }
    m_connections.clear();
    m_trace = trace;
    if (m_trace) {
        m_connections.append(connect(m_trace, &ChartTrace::dataChanged, this, &QQuickItem::update));
    }
    if (m_axis) {
        m_connections.append(connect(m_axis, &FrequencyAxis::rangeChanged, this, &QQuickItem::update));
    }
    clear();
    emit traceChanged();
}

void SpectrogramItem::setAxis(FrequencyAxis *axis)
{
    if (m_axis == axis) {
        return;
    }
    m_axis = axis;
    auto *trace = m_trace.data();
    m_trace = nullptr;
    setTrace(trace);    // reconnects both
    emit axisChanged();
}

void SpectrogramItem::setPointsPerOctave(int value)
{
    value = std::max(0, value);
    if (m_pointsPerOctave == value) {
        return;
    }
    m_pointsPerOctave = value;
    emit settingsChanged();
}

void SpectrogramItem::setMinDb(qreal value)
{
    if (m_minDb == value) {
        return;
    }
    m_minDb = value;
    clear();
    emit settingsChanged();
}

void SpectrogramItem::setMaxDb(qreal value)
{
    if (m_maxDb == value) {
        return;
    }
    m_maxDb = value;
    clear();
    emit settingsChanged();
}

void SpectrogramItem::setPaused(bool value)
{
    if (m_paused == value) {
        return;
    }
    m_paused = value;
    emit settingsChanged();
}

void SpectrogramItem::clear()
{
    ++m_clearGeneration;
    update();
}

QSGNode *SpectrogramItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    QSGNode *root = oldNode;
    QSGSimpleTextureNode *newer = nullptr, *older = nullptr;
    if (!root) {
        root = new QSGNode;
        m_texture = new RowTexture(COLUMNS, ROWS);
        m_texture->setFiltering(QSGTexture::Linear);
        newer = new QSGSimpleTextureNode;
        newer->setTexture(m_texture);
        newer->setOwnsTexture(true);
        older = new QSGSimpleTextureNode;
        older->setTexture(m_texture);
        root->appendChildNode(newer);
        root->appendChildNode(older);
        m_row.assign(4 * COLUMNS, 0);
        m_lastTrace = nullptr;
        m_lastRevision = 0;
        m_head = 0;
    } else {
        newer = static_cast<QSGSimpleTextureNode *>(root->firstChild());
        older = static_cast<QSGSimpleTextureNode *>(newer->nextSibling());
    }

    auto &image = m_texture->image();
    if (m_lastClear != m_clearGeneration || m_lastTrace != m_trace.data()) {
        image.fill(Qt::transparent);
        for (int r = 0; r < ROWS; ++r) {
            m_texture->markRowDirty(r);
        }
        m_lastClear = m_clearGeneration;
        m_lastTrace = m_trace.data();
        m_lastRevision = m_trace ? m_trace->revision() - 1 : 0;
    }

    // a row per source update since the last frame, all with the current
    // data (a frame may come after more than one update)
    if (m_paused && m_trace) {
        m_lastRevision = m_trace->revision();   // what came while paused is skipped
    }
    if (m_trace && m_trace->source() && m_trace->revision() != m_lastRevision) {
        const int count = static_cast<int>(std::min<quint64>(m_trace->revision() - m_lastRevision, ROWS));
        m_lastRevision = m_trace->revision();
        const auto &source = m_trace->source();
        const auto ppo = static_cast<unsigned int>(m_pointsPerOctave ? m_pointsPerOctave : OFF_POINTS_PER_OCTAVE);
        source->lock();
        {
            ChartStats::LockTimer timer;
            Analysis::bandLevels(source, ppo, Analysis::BandQuantity::Level, m_bands);
        }
        source->unlock();
        spectrogramRow(m_bands, FrequencyAxis::LOWER_LIMIT, FrequencyAxis::UPPER_LIMIT,
                       static_cast<float>(m_minDb), static_cast<float>(m_maxDb), m_row.data(), COLUMNS);
        for (int i = 0; i < count; ++i) {
            m_head = (m_head + ROWS - 1) % ROWS;
            std::copy(m_row.begin(), m_row.end(), image.scanLine(m_head));
            m_texture->markRowDirty(m_head);
        }
    }
    // newest at the top: rows head..ROWS-1, then 0..head-1
    const double w = width(), h = height();
    double x0 = 0, x1 = COLUMNS;
    if (m_axis) {
        const LogMap column(FrequencyAxis::LOWER_LIMIT, FrequencyAxis::UPPER_LIMIT, 0, COLUMNS);
        x0 = column(m_axis->min());
        x1 = column(m_axis->max());
    }
    const double split = h * (ROWS - m_head) / ROWS;
    newer->setRect(QRectF(0, 0, w, split));
    newer->setSourceRect(QRectF(x0, m_head, x1 - x0, ROWS - m_head));
    older->setRect(QRectF(0, split, w, h - split));
    older->setSourceRect(QRectF(x0, 0, x1 - x0, m_head));
    newer->markDirty(QSGNode::DirtyMaterial);
    return root;
}

// ColorBarItem

ColorBarItem::ColorBarItem(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

QSGNode *ColorBarItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGSimpleTextureNode *>(oldNode);
    if (!node) {
        QImage image(1, 256, QImage::Format_ARGB32_Premultiplied);
        for (int i = 0; i < 256; ++i) {
            image.setPixel(0, 255 - i, infernoColor(static_cast<float>(i) / 255.f));
        }
        node = new QSGSimpleTextureNode;
        node->setTexture(window()->createTextureFromImage(image));
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);
    }
    node->setRect(boundingRect());
    return node;
}

} // namespace Charts
