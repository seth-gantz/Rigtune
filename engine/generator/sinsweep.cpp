/**
 *  OSM
 *  Copyright (C) 2021  Pavel Smokotnin

 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.

 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.

 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "sinsweep.h"
#include "generatorthread.h"
#include <QtMath>

SinSweep::SinSweep(GeneratorThread *parent) : OutputDevice(parent),
    m_phase(0.0),
    m_start(20.f),
    m_end(20000.f),
    m_duration(1.f)
{
    m_name = "SineSweep";
    m_frequency = m_start;

    connect(parent, &GeneratorThread::enabledChanged, this,  &SinSweep::enabledChanged);
    connect(parent, &GeneratorThread::startFrequencyChanged, this, &SinSweep::setStart);
    connect(parent, &GeneratorThread::endFrequencyChanged, this, &SinSweep::setEnd);
    connect(parent, &GeneratorThread::durationChanged, this, &SinSweep::setDuration);
}

Sample SinSweep::sample()
{
    // one consistent set of parameters per sample
    const float T = m_duration, start = m_start, end = m_end;
    double t = m_phase;
    float phase = 2.f * M_PI * start * T / std::log(end / start);
    phase *= std::exp(std::log(end / start) * t / T) - 1;

    t += 1.0 / m_sampleRate;
    m_phase = t >= T ? 0.0 : t;

    return {m_gain *std::sin(phase)};
}

void SinSweep::setEnd(int end)
{

    m_end = static_cast<float>(end);
    m_frequency = m_start;
}

void SinSweep::setFrequency(int f)
{
    m_frequency = static_cast<float>(f);
}

void SinSweep::setDuration(float duration)
{
    m_duration = duration;
}

void SinSweep::enabledChanged(bool)
{
    m_phase = 0;
}

void SinSweep::setStart(int start)
{
    m_start = static_cast<float>(start);
    m_frequency = m_start;
}

