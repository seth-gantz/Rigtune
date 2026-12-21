// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/cpumeter.h"

#include <QThread>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <sys/resource.h>
#endif

CpuMeter::CpuMeter() : m_lastProcess(processSeconds())
{
    m_wall.start();
}

double CpuMeter::processSeconds()
{
#ifdef Q_OS_WIN
    FILETIME creation, exit, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) {
        return 0;
    }
    auto seconds = [](const FILETIME &time) {
        ULARGE_INTEGER value;
        value.LowPart = time.dwLowDateTime;
        value.HighPart = time.dwHighDateTime;
        return static_cast<double>(value.QuadPart) / 1e7;   // 100 ns units
    };
    return seconds(kernel) + seconds(user);
#else
    rusage usage {};
    if (getrusage(RUSAGE_SELF, &usage) != 0) {
        return 0;
    }
    auto seconds = [](const timeval &time) {
        return static_cast<double>(time.tv_sec) + static_cast<double>(time.tv_usec) / 1e6;
    };
    return seconds(usage.ru_utime) + seconds(usage.ru_stime);
#endif
}

double CpuMeter::sample()
{
    const double process = processSeconds();
    const double wall = static_cast<double>(m_wall.restart()) / 1000.0;
    const double used = process - m_lastProcess;
    m_lastProcess = process;
    if (wall <= 0) {
        return 0;
    }
    const int cores = qMax(1, QThread::idealThreadCount());
    return qBound(0.0, 100.0 * used / (wall * cores), 100.0);
}
