// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef CHARTS_CHARTSTATS_H
#define CHARTS_CHARTSTATS_H

#include <chrono>
#include <cstdint>
#include <mutex>
#include <vector>

namespace Charts {

// How long the plots hold each source's data lock on the render thread
// (PLAN.md §2.4): recorded only while a benchmark has switched it on.
class ChartStats
{
public:
    static ChartStats &instance();

    void start(std::size_t capacity);
    void stop();
    // Drops the samples recorded so far (they stay switched on).
    void clear();
    bool recording() const
    {
        return m_recording;
    }

    void addLockHold(std::chrono::nanoseconds duration);
    std::vector<std::int64_t> lockHolds() const;   // ns

    // Measures one lock: construct after lock(), destroy before unlock().
    class LockTimer
    {
    public:
        LockTimer() : m_start(std::chrono::steady_clock::now()) {}
        ~LockTimer()
        {
            auto &stats = ChartStats::instance();
            if (stats.recording()) {
                stats.addLockHold(std::chrono::steady_clock::now() - m_start);
            }
        }
        LockTimer(const LockTimer &) = delete;
        LockTimer &operator=(const LockTimer &) = delete;

    private:
        std::chrono::steady_clock::time_point m_start;
    };

private:
    mutable std::mutex m_mutex;
    std::vector<std::int64_t> m_lockHolds;
    bool m_recording = false;
};

} // namespace Charts

#endif // CHARTS_CHARTSTATS_H
