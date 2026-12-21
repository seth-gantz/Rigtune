// SPDX-License-Identifier: GPL-3.0-or-later
#include "context/context.h"

#include "audio/client.h"
#include "generator/generator.h"
#include "generator/generatorthread.h"
#include "monitor/inputmonitor.h"
#include "source/measurement.h"
#include "source/sourcelist.h"
#include "source/targettrace.h"

namespace engine {

Context::Context(QObject *parent) : QObject(parent),
    m_audio(std::make_unique<audio::Client>()),
    m_generator(std::make_shared<Generator>(*m_audio)),
    m_targetTrace(std::make_unique<TargetTrace>()),
    m_sources(std::make_shared<SourceList>()),
    m_inputMonitor(std::make_unique<InputMonitor>(*m_audio))
{
    m_sources->setMeasurementFactory([this]() {
        return createMeasurement();
    });

    // Sources emit from their compute threads and the generator from its
    // own; queued delivery brings the messages to this thread.
    connect(m_sources.get(), &SourceList::message, this, &Context::message, Qt::QueuedConnection);
    connect(&m_generator->thread(), &GeneratorThread::message, this, &Context::message, Qt::QueuedConnection);
}

Context::~Context()
{
    // Stop and release every source (Measurements close their streams and
    // timer threads) while the generator and the client still exist.
    m_sources->clean();
    m_sources.reset();
}

audio::Client &Context::audio()
{
    return *m_audio;
}

Generator &Context::generator()
{
    return *m_generator;
}

std::shared_ptr<Generator> Context::sharedGenerator() const
{
    return m_generator;
}

std::shared_ptr<SourceList> Context::sources() const
{
    return m_sources;
}

TargetTrace &Context::targetTrace()
{
    return *m_targetTrace;
}

InputMonitor &Context::inputMonitor()
{
    return *m_inputMonitor;
}

std::shared_ptr<Measurement> Context::createMeasurement()
{
    return std::make_shared<Measurement>(*m_audio, m_generator->thread());
}

} // namespace engine
