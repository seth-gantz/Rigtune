// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_CPUMETER_H
#define APP_CPUMETER_H

#include <QElapsedTimer>

// This process's processor use, for the status bar (DESIGN.md §5.8): the
// process's user and system time since the last sample, over the wall time
// since then times the number of logical processors. 100 % means every
// core busy, as the system monitors of all three platforms show it.
class CpuMeter
{
public:
    CpuMeter();
    double sample();   // percent since the last call (or construction)

    static double processSeconds();   // user + system time of this process so far

private:
    QElapsedTimer m_wall;
    double m_lastProcess;
};

#endif // APP_CPUMETER_H
