// SPDX-License-Identifier: GPL-3.0-or-later
#include "benchmark.h"

#include <algorithm>

#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <rhi/qrhi.h>

#include "chartstats.h"
#include "source/measurement.h"

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <sys/resource.h>
#endif

namespace {

// process CPU time, seconds
double cpuSeconds()
{
#ifdef Q_OS_WIN
    FILETIME creation, exit, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) {
        return 0;
    }
    auto seconds = [](const FILETIME &t) {
        ULARGE_INTEGER v;
        v.LowPart = t.dwLowDateTime;
        v.HighPart = t.dwHighDateTime;
        return static_cast<double>(v.QuadPart) / 1e7;
    };
    return seconds(kernel) + seconds(user);
#else
    rusage usage{};
    getrusage(RUSAGE_SELF, &usage);
    return static_cast<double>(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec)
           + static_cast<double>(usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1e6;
#endif
}

// the p-th percentile (0..1) of ns values, in ms; sorts the values
double percentileMs(std::vector<std::int64_t> &values, double p)
{
    if (values.empty()) {
        return 0;
    }
    std::sort(values.begin(), values.end());
    const auto index = static_cast<size_t>(std::ceil(p * static_cast<double>(values.size()))) - 1;
    return static_cast<double>(values[std::min(index, values.size() - 1)]) / 1e6;
}

double maxMs(const std::vector<std::int64_t> &values)
{
    return values.empty() ? 0 : static_cast<double>(*std::max_element(values.begin(), values.end())) / 1e6;
}

QString graphicsApiName(QSGRendererInterface::GraphicsApi api)
{
    switch (api) {
    case QSGRendererInterface::OpenGL:
        return QStringLiteral("OpenGL");
    case QSGRendererInterface::Direct3D11:
        return QStringLiteral("Direct3D 11");
    case QSGRendererInterface::Direct3D12:
        return QStringLiteral("Direct3D 12");
    case QSGRendererInterface::Vulkan:
        return QStringLiteral("Vulkan");
    case QSGRendererInterface::Metal:
        return QStringLiteral("Metal");
    case QSGRendererInterface::Software:
        return QStringLiteral("Software");
    default:
        return QStringLiteral("other");
    }
}

} // namespace

Benchmark::Benchmark(QQuickWindow *window, Scenario scenario, std::chrono::seconds duration,
                     std::chrono::seconds warmUp, QObject *parent)
    : QObject(parent), m_window(window), m_scenario(std::move(scenario)), m_duration(duration), m_warmUp(warmUp)
{
    m_probe.setTimerType(Qt::PreciseTimer);
    m_probe.setInterval(1);
    connect(&m_probe, &QTimer::timeout, this, [this]() {
        const auto now = std::chrono::steady_clock::now();
        if (m_gaps.size() < m_gaps.capacity()) {
            m_gaps.push_back((now - m_lastTick).count());
        }
        m_lastTick = now;
    });
    connect(m_window, &QQuickWindow::frameSwapped, this, [this]() {
        const auto now = std::chrono::steady_clock::now();
        std::lock_guard<std::mutex> lock(m_frameMutex);
        if (m_recordFrames && m_frames.size() < m_frames.capacity()) {
            m_frames.push_back(now);
        }
    }, Qt::DirectConnection);
    if (m_scenario.requestFrames) {
        // queued to the GUI thread: the next frame is asked for once this
        // one is on screen, so frames follow each other as with an animation
        connect(m_window, &QQuickWindow::frameSwapped, m_window, &QQuickWindow::update, Qt::QueuedConnection);
    }
}

void Benchmark::start()
{
    m_scenario.start();
    m_window->update();
    QTimer::singleShot(m_warmUp, this, &Benchmark::begin);
}

void Benchmark::begin()
{
    const auto seconds = static_cast<size_t>(m_duration.count());
    // room for every sample, so nothing allocates while measuring
    m_gaps.clear();
    m_gaps.reserve(seconds * 1100 + 1000);
    {
        std::lock_guard<std::mutex> lock(m_frameMutex);
        m_frames.clear();
        m_frames.reserve(seconds * 500 + 1000);
        m_recordFrames = true;
    }
    Charts::ChartStats::instance().start(seconds * 200 + 1000);
    m_transformsStart = m_scenario.transforms();
    m_stallsStart = m_scenario.stalls();
    m_cpuStart = cpuSeconds();
    m_start = std::chrono::steady_clock::now();
    m_lastTick = m_start;
    m_probe.start();
    QTimer::singleShot(m_duration, this, &Benchmark::end);
}

void Benchmark::end()
{
    m_probe.stop();
    const auto stop = std::chrono::steady_clock::now();
    Result r;
    r.scenario = m_scenario.name;
    r.seconds = std::chrono::duration<double>(stop - m_start).count();
    r.cpuPercent = 100 * (cpuSeconds() - m_cpuStart) / r.seconds;
    r.transforms = m_scenario.transforms() - m_transformsStart;
    r.transformsExpected = static_cast<quint64>(r.seconds * 1000 / Measurement::TIMER_INTERVAL)
                           * static_cast<quint64>(m_scenario.measurements);
    r.simulatedStalls = m_scenario.stalls() - m_stallsStart;

    r.guiStallMaxMs = maxMs(m_gaps);
    r.guiStallP99Ms = percentileMs(m_gaps, 0.99);

    std::vector<std::int64_t> intervals;
    {
        std::lock_guard<std::mutex> lock(m_frameMutex);
        m_recordFrames = false;
        for (size_t i = 1; i < m_frames.size(); ++i) {
            intervals.push_back((m_frames[i] - m_frames[i - 1]).count());
        }
        r.frames = m_frames.size();
    }
    r.frameIntervalMaxMs = maxMs(intervals);
    r.frameIntervalP50Ms = percentileMs(intervals, 0.5);
    r.frameIntervalP99Ms = percentileMs(intervals, 0.99);

    auto &stats = Charts::ChartStats::instance();
    stats.stop();
    auto holds = stats.lockHolds();
    r.lockHolds = holds.size();
    r.lockHoldMaxMs = maxMs(holds);
    r.lockHoldP99Ms = percentileMs(holds, 0.99);

    r.platform = QGuiApplication::platformName();
    r.graphicsApi = graphicsApiName(m_window->rendererInterface()->graphicsApi());
    r.samples = m_window->format().samples();
    if (auto *rhi = m_window->rhi()) {
        r.adapter = QString::fromUtf8(rhi->driverInfo().deviceName);
    }
    // Mesa's software rasteriser starts a thread per core unless told
    // otherwise; record it, as it changes the numbers (PLAN.md §2.4)
    if (qEnvironmentVariableIsSet("LP_NUM_THREADS")) {
        r.adapter += QStringLiteral(" [LP_NUM_THREADS=%1]").arg(qEnvironmentVariable("LP_NUM_THREADS"));
    }
    emit finished(r);
}

bool Benchmark::Result::meetsTargets() const
{
    // PLAN.md §2.4, and §3.3 when the start was timed
    return guiStallMaxMs <= 100 && guiStallP99Ms <= 20 && frameIntervalP99Ms <= 33 && startupMs < 3000;
}

QString Benchmark::Result::json() const
{
    QJsonObject o;
    o["scenario"] = scenario;
    if (startupMs >= 0) {
        o["startup_ms"] = startupMs;
    }
    o["seconds"] = seconds;
    o["gui_stall_max_ms"] = guiStallMaxMs;
    o["gui_stall_p99_ms"] = guiStallP99Ms;
    o["frame_interval_p50_ms"] = frameIntervalP50Ms;
    o["frame_interval_p99_ms"] = frameIntervalP99Ms;
    o["frame_interval_max_ms"] = frameIntervalMaxMs;
    o["frames"] = static_cast<qint64>(frames);
    o["lock_hold_p99_ms"] = lockHoldP99Ms;
    o["lock_hold_max_ms"] = lockHoldMaxMs;
    o["lock_holds"] = static_cast<qint64>(lockHolds);
    o["cpu_percent"] = cpuPercent;
    o["simulated_stalls"] = static_cast<qint64>(simulatedStalls);
    o["transforms"] = static_cast<qint64>(transforms);
    o["transforms_expected"] = static_cast<qint64>(transformsExpected);
    o["platform"] = platform;
    o["graphics_api"] = graphicsApi;
    o["adapter"] = adapter;
    o["samples"] = samples;
    o["meets_targets"] = meetsTargets();
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

QString Benchmark::Result::table() const
{
    auto row = [](const QString &name, const QString &value, const QString &target) {
        return QStringLiteral("%1 %2 %3\n").arg(name, -34).arg(value, -16).arg(target);
    };
    auto ms = [](double v) {
        return QString::number(v, 'f', 2) + QStringLiteral(" ms");
    };
    QString t;
    t += scenario + QStringLiteral("\n\n");
    t += row(QStringLiteral("Metric"), QStringLiteral("Value"), QStringLiteral("Target"));
    if (startupMs >= 0) {
        t += row(QStringLiteral("Time to a ready window"), QString::number(startupMs) + QStringLiteral(" ms"),
                 QStringLiteral("< 3000 ms"));
    }
    t += row(QStringLiteral("GUI-thread stall, max"), ms(guiStallMaxMs), QStringLiteral("<= 100 ms"));
    t += row(QStringLiteral("GUI-thread stall, 99th percentile"), ms(guiStallP99Ms), QStringLiteral("<= 20 ms"));
    t += row(QStringLiteral("Frame interval, median"), ms(frameIntervalP50Ms), QString());
    t += row(QStringLiteral("Frame interval, 99th percentile"), ms(frameIntervalP99Ms), QStringLiteral("<= 33 ms"));
    t += row(QStringLiteral("Frame interval, max"), ms(frameIntervalMaxMs), QString());
    t += row(QStringLiteral("Frames"), QString::number(frames), QString());
    t += row(QStringLiteral("Lock hold, 99th percentile"), ms(lockHoldP99Ms), QStringLiteral("reported; > 2 ms: review"));
    t += row(QStringLiteral("Lock hold, max"), ms(lockHoldMaxMs), QString());
    t += row(QStringLiteral("CPU (one core = 100 %)"), QString::number(cpuPercent, 'f', 1) + QStringLiteral(" %"),
             QStringLiteral("reported"));
    t += row(QStringLiteral("Transforms / expected"),
             QStringLiteral("%1 / %2").arg(transforms).arg(transformsExpected), QString());
    t += row(QStringLiteral("Simulated interface stalls"), QString::number(simulatedStalls), QStringLiteral("0"));
    t += row(QStringLiteral("Platform, graphics, MSAA"),
             QStringLiteral("%1, %2, %3x").arg(platform, graphicsApi).arg(samples), QString());
    t += row(QStringLiteral("Adapter"), adapter, QString());
    t += row(QStringLiteral("Targets met"), meetsTargets() ? QStringLiteral("yes") : QStringLiteral("NO"), QString());
    return t;
}
