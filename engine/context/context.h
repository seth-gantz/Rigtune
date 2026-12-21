// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ENGINE_CONTEXT_H
#define ENGINE_CONTEXT_H

#include <memory>

#include <QObject>
#include <QString>

namespace audio {
class Client;
}
class Generator;
class GeneratorThread;
class Measurement;
class SourceList;
class TargetTrace;

namespace engine {

class InputMonitor;

// One measurement engine: the audio client, the generator, the source list
// and the target trace, which OSM kept in singletons (ARCHITECTURE §4,
// T6, T22-T24). The app creates one; tests can create their own.
//
// Members are created in this order and destroyed in reverse, so the
// Measurements stop before the generator, and both before the client.
class Context : public QObject
{
    Q_OBJECT

public:
    explicit Context(QObject *parent = nullptr);
    ~Context() override;

    audio::Client &audio();
    Generator &generator();
    std::shared_ptr<Generator> sharedGenerator() const;   // remote::Server takes a shared one
    std::shared_ptr<SourceList> sources() const;
    TargetTrace &targetTrace();
    // Input levels without a Measurement, for Setup and the clip light.
    InputMonitor &inputMonitor();

    // A Measurement wired to this context's client and generator. The
    // source list makes its Measurements with this.
    std::shared_ptr<Measurement> createMeasurement();

signals:
    // A message for the user from a source or the generator. Emitted on
    // the context's thread.
    void message(QString title, QString text);

private:
    std::unique_ptr<audio::Client> m_audio;
    std::shared_ptr<Generator> m_generator;
    std::unique_ptr<TargetTrace> m_targetTrace;
    std::shared_ptr<SourceList> m_sources;
    std::unique_ptr<InputMonitor> m_inputMonitor;
};

} // namespace engine

#endif // ENGINE_CONTEXT_H
