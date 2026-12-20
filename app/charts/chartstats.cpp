// SPDX-License-Identifier: GPL-3.0-or-later
#include "chartstats.h"

namespace Charts {

ChartStats &ChartStats::instance()
{
    static ChartStats stats;
    return stats;
}

void ChartStats::start(std::size_t capacity)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_lockHolds.clear();
    m_lockHolds.reserve(capacity);
    m_recording = true;
}

void ChartStats::stop()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_recording = false;
}

void ChartStats::clear()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_lockHolds.clear();
}

void ChartStats::addLockHold(std::chrono::nanoseconds duration)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    // never grows past the capacity start() reserved: no allocation while
    // the benchmark runs
    if (m_recording && m_lockHolds.size() < m_lockHolds.capacity()) {
        m_lockHolds.push_back(duration.count());
    }
}

std::vector<std::int64_t> ChartStats::lockHolds() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_lockHolds;
}

} // namespace Charts
