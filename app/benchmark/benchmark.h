// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTGALLERY_BENCHMARK_H
#define CHARTGALLERY_BENCHMARK_H

#include <chrono>
#include <mutex>
#include <vector>

#include <QObject>
#include <QTimer>

class QQuickWindow;
class Gallery;

// "Does not freeze the interface" (PLAN.md §2.4), measured on the stress
// page for `duration`:
// * GUI-thread stall: a 1 ms timer on the GUI thread; the gaps between its
//   ticks;
// * frame interval: the time between QQuickWindow::frameSwapped signals,
//   with the page animating so that every frame has something to draw;
// * lock hold time: how long the plots hold each source's data lock on the
//   render thread (Charts::ChartStats);
// * CPU use: process CPU time over wall time, in percent of one core;
// * the simulated interface's stalls and the transforms the measurements
//   made against the number expected, which show whether the engine kept up.
//
// finished() carries the results as one JSON line and a readable table.
class Benchmark : public QObject
{
    Q_OBJECT

public:
    Benchmark(QQuickWindow *window, Gallery *gallery, std::chrono::seconds duration,
              std::chrono::seconds warmUp, QObject *parent = nullptr);

    void start();

    struct Result {
        double seconds = 0;
        double guiStallMaxMs = 0;
        double guiStallP99Ms = 0;
        double frameIntervalP50Ms = 0;
        double frameIntervalP99Ms = 0;
        double frameIntervalMaxMs = 0;
        std::size_t frames = 0;
        double lockHoldP99Ms = 0;
        double lockHoldMaxMs = 0;
        std::size_t lockHolds = 0;
        double cpuPercent = 0;
        quint64 simulatedStalls = 0;
        quint64 transforms = 0;
        quint64 transformsExpected = 0;
        QString platform;
        QString graphicsApi;
        // the GPU, or the software rasteriser (llvmpipe, WARP) that stands
        // in for one: CI runners have no GPU
        QString adapter;
        int samples = 0;

        bool meetsTargets() const;
        QString json() const;
        QString table() const;
    };

signals:
    void finished(const Benchmark::Result &result);

private:
    void begin();
    void end();

    QQuickWindow *m_window;
    Gallery *m_gallery;
    std::chrono::seconds m_duration;
    std::chrono::seconds m_warmUp;

    QTimer m_probe;
    std::chrono::steady_clock::time_point m_lastTick;
    std::vector<std::int64_t> m_gaps;           // ns, GUI thread

    std::mutex m_frameMutex;
    bool m_recordFrames = false;
    std::vector<std::chrono::steady_clock::time_point> m_frames;   // render thread

    std::chrono::steady_clock::time_point m_start;
    double m_cpuStart = 0;
    quint64 m_stallsStart = 0;
};

#endif // CHARTGALLERY_BENCHMARK_H
