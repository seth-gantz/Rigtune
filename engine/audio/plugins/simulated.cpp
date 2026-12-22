// SPDX-License-Identifier: GPL-3.0-or-later
#include "simulated.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <functional>
#include <thread>

#include <QIODevice>

#include "../stream.h"

namespace audio {

namespace {

constexpr double PI = 3.14159265358979323846;

SimulatedSignal::Biquad normalised(double b0, double b1, double b2, double a0, double a1, double a2)
{
    return {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
}

} // namespace

// --- SimulatedSignal::Biquad ------------------------------------------------

SimulatedSignal::Biquad SimulatedSignal::Biquad::peaking(double sampleRate, double frequency,
                                                         double q, double gainDb)
{
    const double A = std::pow(10.0, gainDb / 40.0);
    const double w0 = 2 * PI * frequency / sampleRate;
    const double alpha = std::sin(w0) / (2 * q);
    const double cosw0 = std::cos(w0);
    return normalised(1 + alpha * A, -2 * cosw0, 1 - alpha * A,
                      1 + alpha / A, -2 * cosw0, 1 - alpha / A);
}

SimulatedSignal::Biquad SimulatedSignal::Biquad::lowPass(double sampleRate, double frequency, double q)
{
    const double w0 = 2 * PI * frequency / sampleRate;
    const double alpha = std::sin(w0) / (2 * q);
    const double cosw0 = std::cos(w0);
    return normalised((1 - cosw0) / 2, 1 - cosw0, (1 - cosw0) / 2,
                      1 + alpha, -2 * cosw0, 1 - alpha);
}

SimulatedSignal::Biquad SimulatedSignal::Biquad::highPass(double sampleRate, double frequency, double q)
{
    const double w0 = 2 * PI * frequency / sampleRate;
    const double alpha = std::sin(w0) / (2 * q);
    const double cosw0 = std::cos(w0);
    return normalised((1 + cosw0) / 2, -(1 + cosw0), (1 + cosw0) / 2,
                      1 + alpha, -2 * cosw0, 1 - alpha);
}

std::complex<double> SimulatedSignal::Biquad::response(double frequency, double sampleRate) const
{
    const auto z1 = std::polar(1.0, -2 * PI * frequency / sampleRate);   // z^-1
    const auto z2 = z1 * z1;
    return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
}

std::complex<double> SimulatedSignal::Mic::response(double frequency, double sampleRate) const
{
    std::complex<double> h = gain;
    for (const auto &biquad : filter) {
        h *= biquad.response(frequency, sampleRate);
    }
    return h;
}

// --- SimulatedSignal ----------------------------------------------------------

std::vector<SimulatedSignal::Mic> SimulatedSignal::defaultMics(unsigned int sampleRate)
{
    const double fs = sampleRate;
    auto samples = [fs](double ms) {
        return static_cast<unsigned int>(std::lround(ms * fs / 1000));
    };
    const double butterworth = 1 / std::sqrt(2.0);

    std::vector<Mic> mics(4);
    // close to the source, a +6 dB bump at 1 kHz, 40 dB SNR
    mics[0] = {"Mic 1", samples(1), 1, 0.01, {Biquad::peaking(fs, 1000, 1.4, 6)}};
    // 6 dB down, high-passed at 80 Hz with a dip at 3 kHz, 34 dB SNR
    mics[1] = {"Mic 2", samples(2.5), 0.5, 0.01,
        {Biquad::highPass(fs, 80, butterworth), Biquad::peaking(fs, 3000, 2, -4)}
    };
    // low-passed at 6 kHz, 30 dB SNR
    mics[2] = {"Mic 3", samples(5), 1, 0.03, {Biquad::lowPass(fs, 6000, butterworth)}};
    // inverted polarity, a +4 dB bump at 200 Hz, 20 dB SNR
    mics[3] = {"Mic 4", samples(10), -1, 0.1, {Biquad::peaking(fs, 200, 1, 4)}};
    return mics;
}

SimulatedSignal::SimulatedSignal(std::vector<Mic> mics, std::uint32_t seed)
    : m_reference(seed, REFERENCE_RMS), m_mics(std::move(mics))
{
    unsigned int maxDelay = 0;
    std::uint32_t noiseSeed = seed;
    m_channels.reserve(m_mics.size());
    for (const auto &mic : m_mics) {
        Channel channel{mic, Pink(++noiseSeed, mic.noise * REFERENCE_RMS), {}};
        for (const auto &biquad : mic.filter) {
            channel.sections.push_back({biquad});
        }
        m_channels.push_back(std::move(channel));
        maxDelay = std::max(maxDelay, mic.delay);
    }
    m_history.resize(maxDelay + 1, 0.0);
}

unsigned int SimulatedSignal::channelCount() const
{
    return static_cast<unsigned int>(m_channels.size() + 1);
}

const std::vector<SimulatedSignal::Mic> &SimulatedSignal::mics() const
{
    return m_mics;
}

void SimulatedSignal::generate(float *interleaved, std::size_t frames, const float *external)
{
    const auto size = m_history.size();
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const double reference = external ? external[frame] : m_reference.next();
        m_history[m_write] = reference;
        *interleaved++ = static_cast<float>(reference);

        for (auto &channel : m_channels) {
            double x = m_history[(m_write + size - channel.mic.delay) % size];
            for (auto &section : channel.sections) {
                const auto &c = section.coefficients;
                const double y = c.b0 * x + section.z1;
                section.z1 = c.b1 * x - c.a1 * y + section.z2;
                section.z2 = c.b2 * x - c.a2 * y;
                x = y;
            }
            *interleaved++ = static_cast<float>(channel.mic.gain * x + channel.noise.next());
        }
        m_write = (m_write + 1) % size;
    }
}

// --- SimulatedSignal::Pink ----------------------------------------------------

double SimulatedSignal::Pink::filter(double white, double (&b)[7])
{
    b[0] = 0.99886 * b[0] + white * 0.0555179;
    b[1] = 0.99332 * b[1] + white * 0.0750759;
    b[2] = 0.96900 * b[2] + white * 0.1538520;
    b[3] = 0.86650 * b[3] + white * 0.3104856;
    b[4] = 0.55000 * b[4] + white * 0.5329522;
    b[5] = -0.7616 * b[5] - white * 0.0168980;
    const double pink = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + white * 0.5362;
    b[6] = white * 0.115926;
    return pink;
}

SimulatedSignal::Pink::Pink(std::uint32_t seed, double rms) : m_random(seed), m_scale(0)
{
    // The filter's output variance is the white variance (1/3 for uniform
    // noise in [-1, 1)) times the energy of its impulse response. The
    // slowest section (0.99886) has decayed below 1e-40 after 80000 samples.
    static const double energy = [] {
        double state[7] = {}, sum = 0;
        for (int n = 0; n < 100000; ++n) {
            const double h = filter(n == 0 ? 1.0 : 0.0, state);
            sum += h * h;
        }
        return sum;
    }();
    m_scale = rms / std::sqrt(energy / 3);
}

double SimulatedSignal::Pink::next()
{
    // uniform in [-1, 1), from the 32 bits of one draw
    const double white = static_cast<double>(m_random()) / 2147483648.0 - 1.0;
    return m_scale * filter(white, m_state);
}

// --- SimulatedPlugin::Worker ----------------------------------------------------

// A thread that calls `block` once per BLOCK frames of the steady clock, as
// an interface's driver calls back once per buffer.
class SimulatedPlugin::Worker
{
public:
    Worker(unsigned int sampleRate, std::atomic<std::uint64_t> &stalls,
           std::function<void()> block)
        : m_block(std::move(block)), m_sampleRate(sampleRate), m_stalls(stalls),
          m_thread([this]() {
        run();
    })
    {
    }

    ~Worker()
    {
        stop(std::chrono::milliseconds::zero());
        m_thread.join();
    }

    // Asks the thread to stop and waits up to `timeout` for it. Returns
    // whether it has stopped: then it will not call `block` again.
    bool stop(std::chrono::milliseconds timeout)
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_stop = true;
        m_wake.notify_all();
        return m_wake.wait_for(lock, timeout, [this]() {
            return m_done;
        });
    }

private:
    void run()
    {
        using Clock = std::chrono::steady_clock;
        const auto period = std::chrono::duration_cast<Clock::duration>(
                                std::chrono::duration<double>(double(BLOCK) / m_sampleRate));
        Clock::time_point next;
        for (bool stop = false, first = true; !stop; first = false) {
            m_block();
            // The clock starts after the first block, whose write waits
            // while a Measurement finishes activating (it holds its data
            // mutex).
            if (first) {
                next = Clock::now();
            }
            next += period;

            std::unique_lock<std::mutex> lock(m_mutex);
            if (m_stop) {
                // A write that waited for a closing Measurement is not a
                // stall.
                break;
            }
            // Up to STALL_MS behind, catch up by running the missed blocks
            // at once, as a driver delivers a late buffer: the input stays
            // complete. After a longer stall (a debugger, a suspended
            // laptop), go on from now instead.
            const auto now = Clock::now();
            if (now - next > std::chrono::milliseconds(STALL_MS)) {
                next = now;
                ++m_stalls;
            }
            stop = m_wake.wait_until(lock, next, [this]() {
                return m_stop;
            });
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        m_done = true;
        m_wake.notify_all();
    }

    std::function<void()> m_block;
    const unsigned int m_sampleRate;
    std::atomic<std::uint64_t> &m_stalls;
    std::mutex m_mutex;
    std::condition_variable m_wake;
    bool m_stop = false;
    bool m_done = false;
    std::thread m_thread;   // last: it starts once the members above are set
};

// --- SimulatedPlugin::Loopback --------------------------------------------------

// What the output plays on its first channel, for the inputs to read as
// their reference. Each input stream reads it at its own position, LATENCY
// behind the output, since both run on the same clock in separate threads.
// A reader moves back to that point when an output session starts or ends
// (so a stopped signal is never played again), when its next read would
// pass what the output has written (the output stalled), and when it has
// fallen more than RESYNC behind it (the input stalled).
//
// Before a session's first write the target is negative; those positions
// read as silence. A reader must start there and not at 0: both sides
// advance at the same rate, so a reader that starts ahead of the target
// stays ahead, and reads mostly silence.
class SimulatedPlugin::Loopback
{
public:
    static constexpr std::size_t SIZE = 1 << 16;            // frames
    static constexpr std::int64_t LATENCY = 2 * BLOCK;
    static constexpr std::int64_t RESYNC = 8 * BLOCK;

    struct Reader {
        std::int64_t position = 0;
        std::uint64_t session = 0;
    };

    // A new output session; earlier sessions' writes are ignored.
    std::uint64_t start()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        clear();
        return ++m_session;
    }

    void stop(std::uint64_t session)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (session == m_session) {
            clear();
            ++m_session;
        }
    }

    void write(std::uint64_t session, const float *interleaved, std::size_t frames,
               unsigned int channels)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (session != m_session) {
            return;
        }
        for (std::size_t frame = 0; frame < frames; ++frame) {
            m_ring[static_cast<std::size_t>(m_written) % SIZE] = interleaved[frame * channels];
            ++m_written;
        }
    }

    void read(Reader &reader, float *samples, std::size_t frames)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        const auto target = m_written - LATENCY;
        const auto count = static_cast<std::int64_t>(frames);
        if (reader.session != m_session
                || (m_written > 0 && reader.position + count > m_written)
                || target - reader.position > RESYNC) {
            reader.session = m_session;
            reader.position = target;
        }
        for (std::size_t frame = 0; frame < frames; ++frame, ++reader.position) {
            const bool written = reader.position >= 0 && reader.position < m_written
                                 && m_written - reader.position <= static_cast<std::int64_t>(SIZE);
            samples[frame] = written ? m_ring[static_cast<std::size_t>(reader.position) % SIZE] : 0.f;
        }
    }

private:
    void clear()
    {
        std::fill(m_ring.begin(), m_ring.end(), 0.f);
        m_written = 0;
    }

    std::mutex m_mutex;
    std::vector<float> m_ring = std::vector<float>(SIZE, 0.f);
    std::int64_t m_written = 0;
    std::uint64_t m_session = 0;
};

// --- SimulatedPlugin ------------------------------------------------------------

SimulatedPlugin::SimulatedPlugin(std::vector<SimulatedSignal::Mic> mics, unsigned int sampleRate,
                                 std::uint32_t seed, bool loopback)
    : Plugin(), m_mics(mics.empty() ? SimulatedSignal::defaultMics(sampleRate) : std::move(mics)),
      m_sampleRate(sampleRate), m_seed(seed),
      m_loopback(loopback ? std::make_unique<Loopback>() : nullptr)
{
}

SimulatedPlugin::~SimulatedPlugin()
{
    std::lock_guard<std::mutex> lock(m_workersMutex);
    m_workers.clear();
    m_stopping.clear();
}

void SimulatedPlugin::setConnected(bool connected)
{
    if (m_connected.exchange(connected) != connected) {
        emit deviceListChanged();
    }
}

bool SimulatedPlugin::connected() const
{
    return m_connected;
}

QString SimulatedPlugin::name() const
{
    return QStringLiteral("Simulated");
}

DeviceInfo::List SimulatedPlugin::getDeviceInfoList() const
{
    if (!m_connected) {
        return {};
    }
    DeviceInfo device(DEVICE_ID, name());
    device.setName(QStringLiteral("Simulated interface"));
    QStringList inputs{QStringLiteral("Reference")};
    for (const auto &mic : m_mics) {
        inputs << mic.name;
    }
    device.setInputChannels(inputs);
    if (m_loopback) {
        QStringList outputs;
        for (unsigned int i = 1; i <= OUTPUTS; ++i) {
            outputs << QStringLiteral("Out %1").arg(i);
        }
        device.setOutputChannels(outputs);
    }
    device.setDefaultSampleRate(m_sampleRate);
    device.setSampleRates({std::begin(SAMPLE_RATES), std::end(SAMPLE_RATES)});
    return {device};
}

DeviceInfo::Id SimulatedPlugin::defaultDeviceId(const Direction &mode) const
{
    return (mode == Input || m_loopback) ? DeviceInfo::Id(DEVICE_ID) : DeviceInfo::Id();
}

Format SimulatedPlugin::deviceFormat(const DeviceInfo::Id &id, const Direction &mode) const
{
    if (id != DEVICE_ID) {
        return {};
    }
    if (mode == Output) {
        return m_loopback ? Format{m_sampleRate, OUTPUTS} : Format{};
    }
    return {m_sampleRate, static_cast<unsigned int>(m_mics.size() + 1)};
}

bool SimulatedPlugin::canSetSampleRate(const DeviceInfo::Id &id) const
{
    return id == DEVICE_ID;
}

bool SimulatedPlugin::setSampleRate(const DeviceInfo::Id &id, unsigned int rate)
{
    if (id != DEVICE_ID
            || std::find(std::begin(SAMPLE_RATES), std::end(SAMPLE_RATES), rate) == std::end(SAMPLE_RATES)) {
        return false;
    }
    m_sampleRate = rate;
    return true;
}

Stream *SimulatedPlugin::open(const DeviceInfo::Id &id, const Direction &mode, const Format &,
                              QIODevice *endpoint)
{
    if (id != DEVICE_ID || !endpoint || !m_connected) {
        return nullptr;
    }
    if (mode == Output) {
        return m_loopback ? openOutput(endpoint) : nullptr;
    }
    return openInput(endpoint);
}

Stream *SimulatedPlugin::openInput(QIODevice *endpoint)
{
    // Like the other backends, the stream has the device's format.
    auto *stream = new Stream(deviceFormat(DEVICE_ID, Input));
    stream->setBufferSize(BLOCK);
    // open() may run on a short-lived thread (Measurement opens from
    // std::async); deleteLater() needs a thread with an event loop.
    stream->moveToThread(thread());
    endpoint->open(QIODevice::WriteOnly);

    auto signal = std::make_shared<SimulatedSignal>(m_mics, m_seed);
    auto buffer = std::make_shared<std::vector<float>>(BLOCK * signal->channelCount());
    auto reference = std::make_shared<std::vector<float>>(m_loopback ? BLOCK : 0);
    auto reader = std::make_shared<Loopback::Reader>();
    auto block = [signal, buffer, reference, reader, loopback = m_loopback.get(), endpoint]() {
        if (loopback) {
            loopback->read(*reader, reference->data(), BLOCK);
        }
        signal->generate(buffer->data(), BLOCK, loopback ? reference->data() : nullptr);
        if (endpoint->isWritable()) {
            endpoint->write(reinterpret_cast<const char *>(buffer->data()),
                            static_cast<qint64>(buffer->size() * sizeof(float)));
        }
    };
    {
        std::lock_guard<std::mutex> lock(m_workersMutex);
        m_workers[stream] = std::make_unique<Worker>(m_sampleRate, m_stalls, std::move(block));
    }
    connect(stream, &Stream::closeMe, this, [this, stream, endpoint]() {
        closeStream(stream, endpoint);
    }, Qt::DirectConnection);
    return stream;
}

Stream *SimulatedPlugin::openOutput(QIODevice *endpoint)
{
    auto *stream = new Stream(deviceFormat(DEVICE_ID, Output));
    stream->setBufferSize(BLOCK);
    stream->moveToThread(thread());
    if (endpoint->openMode() == QIODevice::NotOpen) {
        endpoint->open(QIODevice::ReadOnly);
    }

    const auto session = m_loopback->start();
    auto buffer = std::make_shared<std::vector<float>>(BLOCK * OUTPUTS);
    auto block = [session, buffer, loopback = m_loopback.get(), endpoint]() {
        if (endpoint->isReadable()) {
            endpoint->read(reinterpret_cast<char *>(buffer->data()),
                           static_cast<qint64>(buffer->size() * sizeof(float)));
            loopback->write(session, buffer->data(), BLOCK, OUTPUTS);
        }
    };
    {
        std::lock_guard<std::mutex> lock(m_workersMutex);
        m_workers[stream] = std::make_unique<Worker>(m_sampleRate, m_stalls, std::move(block));
    }
    connect(stream, &Stream::closeMe, this, [this, stream, endpoint, session]() {
        closeStream(stream, endpoint);
        m_loopback->stop(session);
    }, Qt::DirectConnection);
    return stream;
}

// Measurement closes its stream while it holds its data mutex (setActive),
// and its writeData() takes that mutex. A worker that is already waiting
// there cannot stop until close() returns, so this waits for it only
// briefly; in that case the write completes just after, and the plugin
// joins the thread when it is destroyed. Otherwise the worker stops within
// the wait, and never calls its block again.
void SimulatedPlugin::closeStream(Stream *stream, QIODevice *endpoint)
{
    std::unique_ptr<Worker> worker;
    {
        std::lock_guard<std::mutex> lock(m_workersMutex);
        auto it = m_workers.find(stream);
        if (it != m_workers.end()) {
            worker = std::move(it->second);
            m_workers.erase(it);
        }
    }
    if (worker && !worker->stop(std::chrono::milliseconds(50))) {
        std::lock_guard<std::mutex> lock(m_workersMutex);
        m_stopping.push_back(std::move(worker));
    }
    worker.reset();
    if (endpoint->isOpen()) {
        endpoint->close();
    }
    stream->deleteLater();
}

const std::vector<SimulatedSignal::Mic> &SimulatedPlugin::mics() const
{
    return m_mics;
}

std::uint64_t SimulatedPlugin::stalls() const
{
    return m_stalls;
}

} // namespace audio
