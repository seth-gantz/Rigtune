// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_SPECTROGRAMITEM_H
#define CHARTS_SPECTROGRAMITEM_H

#include <QColor>
#include <QImage>
#include <QPointer>
#include <QQuickItem>
#include <QSGTexture>

#include "analysis/bandlevels.h"
#include "charttrace.h"
#include "frequencyaxis.h"

QT_BEGIN_NAMESPACE
class QRhiTexture;
QT_END_NAMESPACE

namespace Charts {

// The colour of `t` in 0..1 on the inferno map, as 8-bit RGBA.
QRgb infernoColor(float t);

// Fills one spectrogram row: `columns` pixels for frequencies spaced evenly
// in log frequency from `lowest` to `highest` (at pixel centres), each the
// level of the bands around it, interpolated in log frequency, mapped from
// minDb..maxDb onto inferno. Pixels outside the bands are transparent.
// `rgba` gets 4 bytes per pixel in R, G, B, A order (the texture's format).
// Public for tests/tst_chartgeometry.
void spectrogramRow(const std::vector<Analysis::Band> &bands, double lowest, double highest,
                    float minDb, float maxDb, uchar *rgba, int columns);

// A texture that keeps its image on the CPU and uploads only the rows that
// changed (docs/ARCHITECTURE.md §5).
class RowTexture : public QSGTexture
{
public:
    RowTexture(int columns, int rows);
    ~RowTexture() override;

    QImage &image()
    {
        return m_image;
    }
    void markRowDirty(int row);

    qint64 comparisonKey() const override;
    QRhiTexture *rhiTexture() const override;
    QSize textureSize() const override;
    bool hasAlphaChannel() const override;
    bool hasMipmaps() const override;
    void commitTextureOperations(QRhi *rhi, QRhiResourceUpdateBatch *resourceUpdates) override;

private:
    QImage m_image;
    QRhiTexture *m_texture = nullptr;
    std::vector<char> m_dirty;
    bool m_allDirty = true;
};

// The spectrogram (DESIGN.md §5.2, §9.5): one trace's level per frequency
// over time, newest at the top. Each update of the source adds a row of
// 1/N-octave levels (1/48 octave when smoothing is Off); the frequency axis
// is the plot stack's, so zoom and pan move it with the other plots. Rows
// are coloured as they are written, so a new dB range starts again; paused,
// it adds no rows, and resuming does not add the updates it missed.
class SpectrogramItem : public QQuickItem
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Spectrogram)
    Q_PROPERTY(Charts::ChartTrace *trace READ trace WRITE setTrace NOTIFY traceChanged)
    Q_PROPERTY(Charts::FrequencyAxis *axis READ axis WRITE setAxis NOTIFY axisChanged)
    Q_PROPERTY(int pointsPerOctave READ pointsPerOctave WRITE setPointsPerOctave NOTIFY settingsChanged)
    Q_PROPERTY(qreal minDb READ minDb WRITE setMinDb NOTIFY settingsChanged)
    Q_PROPERTY(qreal maxDb READ maxDb WRITE setMaxDb NOTIFY settingsChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY settingsChanged)
    Q_PROPERTY(int rows READ rows CONSTANT)
    // seconds per row: a source updates every 80 ms
    Q_PROPERTY(qreal rowInterval READ rowInterval CONSTANT)

public:
    static constexpr int COLUMNS = 1024;
    static constexpr int ROWS = 256;
    static constexpr int OFF_POINTS_PER_OCTAVE = 48;

    explicit SpectrogramItem(QQuickItem *parent = nullptr);

    ChartTrace *trace() const
    {
        return m_trace;
    }
    void setTrace(ChartTrace *trace);
    FrequencyAxis *axis() const
    {
        return m_axis;
    }
    void setAxis(FrequencyAxis *axis);
    int pointsPerOctave() const
    {
        return m_pointsPerOctave;
    }
    void setPointsPerOctave(int value);
    qreal minDb() const
    {
        return m_minDb;
    }
    void setMinDb(qreal value);
    qreal maxDb() const
    {
        return m_maxDb;
    }
    void setMaxDb(qreal value);
    bool paused() const
    {
        return m_paused;
    }
    void setPaused(bool value);
    int rows() const
    {
        return ROWS;
    }
    qreal rowInterval() const;

    // Starts again with an empty history.
    Q_INVOKABLE void clear();

signals:
    void traceChanged();
    void axisChanged();
    void settingsChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;

private:
    QPointer<ChartTrace> m_trace;
    QPointer<FrequencyAxis> m_axis;
    QList<QMetaObject::Connection> m_connections;
    int m_pointsPerOctave = 12;
    qreal m_minDb = -90;    // OSM's defaults
    qreal m_maxDb = 10;
    bool m_paused = false;
    quint64 m_clearGeneration = 1;

    // render thread
    std::vector<Analysis::Band> m_bands;
    std::vector<uchar> m_row;
    RowTexture *m_texture = nullptr;
    const ChartTrace *m_lastTrace = nullptr;
    quint64 m_lastRevision = 0;
    quint64 m_lastClear = 0;
    int m_head = 0;
};

// The colour bar beside the spectrogram: inferno from bottom (minDb) to
// top (maxDb).
class ColorBarItem : public QQuickItem
{
    Q_OBJECT
    QML_NAMED_ELEMENT(ColorBar)

public:
    explicit ColorBarItem(QQuickItem *parent = nullptr);

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;
};

} // namespace Charts

#endif // CHARTS_SPECTROGRAMITEM_H
