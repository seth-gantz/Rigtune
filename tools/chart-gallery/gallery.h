// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTGALLERY_GALLERY_H
#define CHARTGALLERY_GALLERY_H

#include <memory>

#include <QObject>
#include <QSharedPointer>

#include "charttrace.h"
#include "context/context.h"

namespace audio {
class SimulatedPlugin;
}
class Measurement;

// The data behind the gallery's pages (PLAN.md §2.2):
// * four synthetic traces, fixed sources built from the simulated mics'
//   filters, for the pages that should look the same every time;
// * four live traces: real Measurements (48 kHz, FFT 16384, the engine's
//   defaults) of the simulated interface's four mics, for the spectrogram,
//   level and stress pages.
class Gallery : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QList<Charts::ChartTrace *> synthetic READ synthetic CONSTANT)
    Q_PROPERTY(QList<Charts::ChartTrace *> live READ live CONSTANT)
    Q_PROPERTY(bool measuring READ measuring WRITE setMeasuring NOTIFY measuringChanged)

public:
    explicit Gallery(QObject *parent = nullptr);
    ~Gallery() override;

    QList<Charts::ChartTrace *> synthetic() const
    {
        return m_synthetic;
    }
    QList<Charts::ChartTrace *> live() const
    {
        return m_live;
    }
    bool measuring() const
    {
        return m_measuring;
    }
    void setMeasuring(bool measuring);

    // the trace colours, slot by slot, from Theme.traceColors (DESIGN.md §9.2)
    Q_INVOKABLE void setColors(const QVariantList &colors);

    const audio::SimulatedPlugin &plugin() const
    {
        return *m_plugin;
    }
    // transforms of all live measurements since the last reset
    quint64 transforms() const;
    void resetTransforms();

signals:
    void measuringChanged();

private:
    engine::Context m_context;
    QSharedPointer<audio::SimulatedPlugin> m_plugin;
    std::vector<std::shared_ptr<Measurement>> m_measurements;
    std::vector<Shared::Source> m_syntheticSources;
    QList<Charts::ChartTrace *> m_synthetic;
    QList<Charts::ChartTrace *> m_live;
    std::shared_ptr<std::atomic<quint64>> m_transforms;
    bool m_measuring = false;
};

#endif // CHARTGALLERY_GALLERY_H
