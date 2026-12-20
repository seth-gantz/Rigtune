// SPDX-License-Identifier: GPL-3.0-or-later
#include "gallery.h"

#include <cmath>
#include <complex>
#include <random>

#include <QCoreApplication>

#include "abstract/source.h"
#include "audio/client.h"
#include "audio/plugins/simulated.h"
#include "source/measurement.h"

namespace {

constexpr unsigned int SAMPLE_RATE = 48000;
constexpr unsigned int FFT_SIZE = 16384;

// A fixed source with the response of one simulated mic's filter, a small
// residual delay, plausible coherence and noise, an RTA spectrum and an
// impulse response: what a settled measurement of that mic would show.
class SyntheticSource : public Abstract::Source
{
public:
    SyntheticSource(const audio::SimulatedSignal::Mic &mic, unsigned int index)
        : Abstract::Source(nullptr)
    {
        std::mt19937 random(100 + index);
        std::normal_distribution<float> noise(0.f, 1.f);
        const double residual = 0.05e-3 * (index + 1);     // s

        auto filter = [&mic](double f) {
            std::complex<double> h = mic.gain;
            for (const auto &biquad : mic.filter) {
                h *= biquad.response(f, SAMPLE_RATE);
            }
            return h;
        };

        std::vector<FTData> ft(FFT_SIZE / 2);
        for (unsigned int i = 0; i < ft.size(); ++i) {
            const double f = double(i) * SAMPLE_RATE / FFT_SIZE;
            auto h = filter(std::max(f, 1.0)) * std::polar(1.0, -2 * M_PI * f * residual);
            // coherence falls off below 40 Hz and above 16 kHz
            const double lowRoll = 1 / (1 + std::pow(40 / std::max(f, 1.0), 4));
            const double highRoll = 1 / (1 + std::pow(f / 16000, 6));
            const double c = std::clamp(0.995 * lowRoll * highRoll - 0.02 * std::abs(noise(random)), 0.0, 0.999);
            const double jitter = (1 - c) * 2;      // dB, more where coherence is low
            const double magnitude = std::abs(h) * std::pow(10, jitter * noise(random) / 20);
            ft[i].frequency = static_cast<float>(f);
            ft[i].magnitude = static_cast<float>(magnitude);
            ft[i].phase.polar(static_cast<float>(std::arg(h) + 0.05 * (1 - c) * noise(random)));
            ft[i].coherence = static_cast<float>(c);
            // RTA: pink noise at -30 dBFS per band through the filter
            const double pink = std::pow(10, -45.0 / 20) / std::sqrt(std::max(f, 10.0) / 1000);
            ft[i].module = static_cast<float>(pink * std::abs(h) * (1 + 0.15 * noise(random)));
            ft[i].peakSquared = ft[i].module * ft[i].module * 2.f;
        }
        setFrequencyDomainData(std::move(ft));

        // the filter's impulse response, from the residual delay on
        std::vector<TimeData> td(FFT_SIZE);
        std::vector<double> h(FFT_SIZE, 0.0);
        const auto start = static_cast<size_t>(FFT_SIZE / 2 + std::lround(residual * SAMPLE_RATE));
        h[start] = mic.gain;
        for (const auto &biquad : mic.filter) {
            double z1 = 0, z2 = 0;
            for (size_t n = start; n < h.size(); ++n) {
                const double x = h[n];
                const double y = biquad.b0 * x + z1;
                z1 = biquad.b1 * x - biquad.a1 * y + z2;
                z2 = biquad.b2 * x - biquad.a2 * y;
                h[n] = y;
            }
        }
        for (unsigned int i = 0; i < td.size(); ++i) {
            td[i].time = 1000.f * (static_cast<float>(i) - FFT_SIZE / 2.f) / SAMPLE_RATE;
            td[i].value = Complex(static_cast<float>(h[i] + 0.002 * noise(random)), 0.f);
        }
        setTimeDomainData(std::move(td));
        setSampleRate(SAMPLE_RATE);
    }

    Shared::Source clone() const override
    {
        return {};
    }
};

} // namespace

Gallery::Gallery(QObject *parent)
    : QObject(parent),
      m_plugin(QSharedPointer<audio::SimulatedPlugin>::create()),
      m_transforms(std::make_shared<std::atomic<quint64>>(0))
{
    // Every backend deletes a closed stream with deleteLater(), which needs
    // the event loop. exec() still deletes those after aboutToQuit; a stream
    // closed later, in the destructor, would leak.
    if (auto *app = QCoreApplication::instance()) {
        connect(app, &QCoreApplication::aboutToQuit, this, [this]() {
            setMeasuring(false);
        });
    }
    m_context.audio().addPlugin(m_plugin);
    const auto &mics = m_plugin->mics();
    for (unsigned int i = 0; i < mics.size(); ++i) {
        Shared::Source source(std::make_shared<SyntheticSource>(mics[i], i));
        m_syntheticSources.push_back(source);
        auto *trace = new Charts::ChartTrace(source, this);
        trace->setName(mics[i].name);
        m_synthetic.append(trace);

        auto measurement = m_context.createMeasurement();
        measurement->setActive(false);
        measurement->setReferenceChanel(0);
        measurement->setDataChanel(static_cast<int>(i + 1));
        // the mic's delay, as the Setup assistant would set it
        measurement->setDelay(static_cast<int>(mics[i].delay));
        measurement->setDeviceId(audio::SimulatedPlugin::DEVICE_ID);
        auto counter = m_transforms;
        connect(measurement.get(), &Abstract::Source::readyRead, this, [counter]() {
            ++*counter;
        }, Qt::DirectConnection);
        m_measurements.push_back(measurement);
        auto *liveTrace = new Charts::ChartTrace(Shared::Source(measurement), this);
        liveTrace->setName(mics[i].name);
        m_live.append(liveTrace);
    }
}

Gallery::~Gallery()
{
    for (auto &measurement : m_measurements) {
        measurement->setActive(false);
    }
}

void Gallery::setColors(const QVariantList &colors)
{
    for (int i = 0; i < m_synthetic.size() && i < colors.size(); ++i) {
        const QColor color(colors[i].toString());
        m_synthetic[i]->setColor(color);
        m_live[i]->setColor(color);
    }
}

void Gallery::setMeasuring(bool measuring)
{
    if (m_measuring == measuring) {
        return;
    }
    m_measuring = measuring;
    for (auto &measurement : m_measurements) {
        measurement->setActive(measuring);
    }
    emit measuringChanged();
}

quint64 Gallery::transforms() const
{
    return *m_transforms;
}

void Gallery::resetTransforms()
{
    *m_transforms = 0;
}
