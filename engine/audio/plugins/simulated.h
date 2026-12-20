// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef AUDIO_PLUGINS_SIMULATED_H
#define AUDIO_PLUGINS_SIMULATED_H

#include <atomic>
#include <complex>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <random>
#include <vector>

#include <QString>

#include "../plugin.h"

namespace audio {

// A test signal with a known answer (PLAN §2.2). Channel 0 is the
// reference: pink noise at REFERENCE_RMS. Each further channel is a
// "microphone": the reference delayed by a whole number of samples,
// filtered by a cascade of biquads and scaled, plus its own pink noise.
//
// Everything is computed in double from std::mt19937 (whose sequence the
// C++ standard fixes) with a fixed seed, and the samples do not depend on
// the block size, so a seed gives the same samples on every platform.
class SimulatedSignal
{
public:
    // y[n] = b0 x[n] + b1 x[n-1] + b2 x[n-2] - a1 y[n-1] - a2 y[n-2]
    struct Biquad {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

        // Designs from R. Bristow-Johnson's Audio EQ Cookbook.
        static Biquad peaking(double sampleRate, double frequency, double q, double gainDb);
        static Biquad lowPass(double sampleRate, double frequency, double q);
        static Biquad highPass(double sampleRate, double frequency, double q);

        std::complex<double> response(double frequency, double sampleRate) const;
    };

    struct Mic {
        QString name;
        unsigned int delay = 0;     // samples
        double gain = 1;            // linear; negative inverts the polarity
        double noise = 0;           // RMS of the mic's own noise / REFERENCE_RMS
        std::vector<Biquad> filter;

        // gain times the filter's response, without the delay
        std::complex<double> response(double frequency, double sampleRate) const;
    };

    static constexpr double REFERENCE_RMS = 0.1;    // -20 dBFS

    // Four mics with different delays, filters, polarity and noise (see
    // the definition).
    static std::vector<Mic> defaultMics(unsigned int sampleRate);

    SimulatedSignal(std::vector<Mic> mics, std::uint32_t seed);

    unsigned int channelCount() const;
    const std::vector<Mic> &mics() const;

    // Writes `frames` interleaved frames of channelCount() samples.
    void generate(float *interleaved, std::size_t frames);

private:
    // Paul Kellet's "refined" pink-noise filter (within 0.05 dB of
    // -3 dB/octave above 9.2 Hz at 44.1 kHz), driven by uniform white noise
    // and scaled to a given RMS.
    class Pink
    {
    public:
        Pink(std::uint32_t seed, double rms);
        double next();
        static double filter(double white, double (&state)[7]);

    private:
        std::mt19937 m_random;
        double m_scale;
        double m_state[7] = {};
    };

    struct Section {
        Biquad coefficients;
        double z1 = 0, z2 = 0;      // transposed direct form II
    };

    struct Channel {
        Mic mic;
        Pink noise;
        std::vector<Section> sections;
    };

    Pink m_reference;
    std::vector<Channel> m_channels;
    std::vector<Mic> m_mics;
    std::vector<double> m_history;  // the reference, for the delays
    std::size_t m_write = 0;
};

// An audio interface that plays SimulatedSignal on its inputs, in real time.
// For the tests, the chart gallery and --benchmark: only they add it, with
// Client::addPlugin(), and the app never offers it (PLAN §2.2).
//
// Each opened stream gets its own thread and its own SimulatedSignal with
// the plugin's seed, and writes BLOCK frames at a time, paced by the clock.
// The device has inputs only.
class SimulatedPlugin : public Plugin
{
    Q_OBJECT

public:
    static constexpr const char *DEVICE_ID = "simulated";
    static constexpr unsigned int BLOCK = 256;      // frames per write
    static constexpr unsigned int STALL_MS = 500;   // see stalls()

    // No mics: SimulatedSignal::defaultMics(sampleRate).
    explicit SimulatedPlugin(std::vector<SimulatedSignal::Mic> mics = {},
                             unsigned int sampleRate = 48000, std::uint32_t seed = 1);
    ~SimulatedPlugin() override;

    QString name() const override;
    DeviceInfo::List getDeviceInfoList() const override;
    DeviceInfo::Id defaultDeviceId(const Direction &mode) const override;

    Format deviceFormat(const DeviceInfo::Id &id, const Direction &mode) const override;
    Stream *open(const DeviceInfo::Id &id, const Direction &mode, const Format &format,
                 QIODevice *endpoint) override;

    const std::vector<SimulatedSignal::Mic> &mics() const;

    // How often a stream fell more than STALL_MS behind the clock (a slow
    // machine, a debugger) and went on from the current time, so that some
    // input time is missing. Less than that is caught up at once.
    std::uint64_t stalls() const;

private:
    class Writer;

    std::vector<SimulatedSignal::Mic> m_mics;
    unsigned int m_sampleRate;
    std::uint32_t m_seed;

    std::mutex m_writersMutex;
    std::map<Stream *, std::unique_ptr<Writer>> m_writers;
    std::vector<std::unique_ptr<Writer>> m_stopping;   // see open()
    std::atomic<std::uint64_t> m_stalls = 0;
};

} // namespace audio

#endif // AUDIO_PLUGINS_SIMULATED_H
