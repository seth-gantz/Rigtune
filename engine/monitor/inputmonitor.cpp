// SPDX-License-Identifier: GPL-3.0-or-later
#include "monitor/inputmonitor.h"

#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

#include <QIODevice>

#include "audio/client.h"
#include "math/meter.h"

namespace engine {

namespace {

// Meter::dB() of an empty meter is 10·log10(DBL_MIN), about -3077 dB, and
// peakdB() of silence is -inf. The meter's running sum also keeps a
// rounding residue after loud samples leave its window: silence after a
// -23 dBFS sine reads about -190 dB. All of these mean "nothing". The
// quietest real input is a 24-bit converter's least significant bit,
// -144 dBFS; anything below -160 dBFS reads as -inf.
constexpr double FLOOR_DB = -160;

double clean(double dB)
{
    return std::isfinite(dB) && dB > FLOOR_DB ? dB : -std::numeric_limits<double>::infinity();
}

} // namespace

struct InputMonitor::State {
    struct Channel {
        Meter fast {Weighting::Z, Meter::Fast};
        Meter slow {Weighting::Z, Meter::Slow};
        bool clipped = false;
    };

    void reset(unsigned int channelCount, unsigned int sampleRate)
    {
        channels.clear();
        for (unsigned int i = 0; i < channelCount; ++i) {
            auto channel = std::make_unique<Channel>();
            channel->fast.setSampleRate(sampleRate);
            channel->slow.setSampleRate(sampleRate);
            channels.push_back(std::move(channel));
        }
    }

    mutable std::mutex mutex;
    bool open = false;   // false: the sink drops what it gets
    float clipAmplitude = std::pow(10.f, static_cast<float>(DEFAULT_CLIP_LEVEL) / 20.f);
    double clipLevel = DEFAULT_CLIP_LEVEL;
    std::vector<std::unique_ptr<Channel>> channels;   // Meter cannot be moved
};

// The device the backend writes the input to, as interleaved floats. One
// per stream; it holds the state, so a late write from a backend thread
// after close() lands in a state the monitor may already have replaced,
// and is dropped.
class InputMonitor::Sink : public QIODevice
{
public:
    explicit Sink(std::shared_ptr<State> state) : m_state(std::move(state)) {}

protected:
    qint64 writeData(const char *data, qint64 size) override
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        const auto channelCount = m_state->channels.size();
        if (!m_state->open || channelCount == 0) {
            return size;
        }
        const auto frames = static_cast<std::size_t>(size) / (channelCount * sizeof(float));
        const float clip = m_state->clipAmplitude;
        float sample;
        for (std::size_t frame = 0, offset = 0; frame < frames; ++frame) {
            for (auto &channel : m_state->channels) {
                std::memcpy(&sample, data + offset, sizeof(float));
                offset += sizeof(float);
                channel->fast.add(sample);
                channel->slow.add(sample);
                if (std::abs(sample) >= clip) {
                    channel->clipped = true;
                }
            }
        }
        return size;
    }

    qint64 readData(char *, qint64) override
    {
        return -1;
    }

private:
    std::shared_ptr<State> m_state;
};

InputMonitor::InputMonitor(audio::Client &client, QObject *parent) : QObject(parent),
    m_client(client),
    m_state(std::make_shared<State>())
{
}

InputMonitor::~InputMonitor()
{
    close();
}

bool InputMonitor::open(const audio::DeviceInfo::Id &id)
{
    close();

    const auto format = m_client.deviceInputFormat(id);
    if (!format.isValid()) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->reset(format.channelCount, format.sampleRate);
        m_state->open = true;
    }

    auto sink = std::make_shared<Sink>(m_state);
    auto *stream = m_client.openInput(id, sink.get(), format);
    if (!stream) {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->open = false;
        m_state->channels.clear();
        return false;
    }

    // The backend writes to the sink until it deletes the stream, which
    // may be after close() (ARCHITECTURE §8): the sink lives until then.
    connect(stream, &QObject::destroyed, stream, [sink]() {}, Qt::DirectConnection);
    connect(stream, &audio::Stream::sampleRateChanged, this, &InputMonitor::onSampleRateChanged);
    m_sink = std::move(sink);
    m_stream = stream;
    m_deviceId = id;
    emit openChanged();
    emit formatChanged();
    return true;
}

void InputMonitor::close()
{
    const bool wasOpen = !m_stream.isNull();
    {
        // Not held across Stream::close(): a backend may wait there for a
        // write that needs this mutex.
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->open = false;
        m_state->channels.clear();
    }
    if (m_stream) {
        m_stream->disconnect(this);
        m_stream->close();
    }
    m_stream = nullptr;
    m_sink.reset();
    m_deviceId.clear();
    if (wasOpen) {
        emit openChanged();
        emit formatChanged();
    }
}

bool InputMonitor::isOpen() const
{
    return !m_stream.isNull();
}

audio::DeviceInfo::Id InputMonitor::deviceId() const
{
    return m_deviceId;
}

audio::Format InputMonitor::format() const
{
    return m_stream ? m_stream->format() : audio::Format {};
}

unsigned int InputMonitor::bufferSize() const
{
    return m_stream ? m_stream->bufferSize() : 0;
}

InputMonitor::Level InputMonitor::level(unsigned int channel) const
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    if (channel >= m_state->channels.size()) {
        return {};
    }
    const auto &c = *m_state->channels[channel];
    return {clean(c.fast.dB()), clean(c.slow.dB()), clean(c.slow.peakdB()), c.clipped};
}

QList<InputMonitor::Level> InputMonitor::levels() const
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    QList<Level> list;
    list.reserve(static_cast<qsizetype>(m_state->channels.size()));
    for (const auto &c : m_state->channels) {
        list.push_back({clean(c->fast.dB()), clean(c->slow.dB()), clean(c->slow.peakdB()), c->clipped});
    }
    return list;
}

double InputMonitor::clipLevel() const
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->clipLevel;
}

void InputMonitor::setClipLevel(double dBFS)
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    m_state->clipLevel = dBFS;
    m_state->clipAmplitude = std::pow(10.f, static_cast<float>(dBFS) / 20.f);
}

void InputMonitor::resetClip()
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    for (auto &channel : m_state->channels) {
        channel->clipped = false;
    }
}

void InputMonitor::onSampleRateChanged()
{
    if (!m_stream) {
        return;
    }
    const auto format = m_stream->format();
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        if (m_state->open) {
            m_state->reset(format.channelCount, format.sampleRate);
        }
    }
    emit formatChanged();
}

} // namespace engine
