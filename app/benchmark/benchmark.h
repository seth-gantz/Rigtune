// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_BENCHMARK_H
#define APP_BENCHMARK_H

#include <chrono>
#include <functional>
#include <mutex>
#include <vector>

#include <QObject>
#include <QTimer>

class QQuickWindow;

// "Does not freeze the interface" (PLAN.md §2.4, §3.3), measured for
// `duration` in chart-gallery's stress page and in the app:
// * GUI-thread stall: a 1 ms timer on the GUI thread; the gaps between its
//   ticks;
// * frame interval: the time between QQuickWindow::frameSwapped signals,
//   with something to draw in every frame (the stress page animates; the
//   app asks for the next frame after each one);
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
    // what runs while the benchmark measures
    struct Scenario {
        QString name;                          // in the results
        int measurements = 4;                  // live transfer functions
        std::function<void()> start;           // starts them; the warm-up follows
        std::function<quint64()> transforms;   // transforms they made so far
        std::function<quint64()> stalls;       // the simulated interface's stalls so far
        bool requestFrames = false;            // ask for a frame after every frame
    };

    Benchmark(QQuickWindow *window, Scenario scenario, std::chrono::seconds duration,
              std::chrono::seconds warmUp, QObject *parent = nullptr);

    void start();

    struct Result {
        QString scenario;
        qint64 startupMs = -1;     // the app's time to a ready window; -1: not measured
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
    Scenario m_scenario;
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
    quint64 m_transformsStart = 0;
};

#endif // APP_BENCHMARK_H
