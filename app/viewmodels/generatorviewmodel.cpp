// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodels/generatorviewmodel.h"

#include <QSet>

#include "generator/generator.h"
#include "persistence/settings.h"
#include "viewmodels/devicelistviewmodel.h"
#include "viewmodels/format.h"

namespace {

// Display order of DESIGN.md §5.1 and the engine's type index for each
// (GeneratorThread: 0 pink, 1 white, 2 sine, 3 sweep, 4 Music-Noise,
// 5 burst, 6 MLS, 7 brown, 8 sine burst). Music-Noise is not offered
// (PARITY.md §4, PLAN open question 5).
struct SignalType {
    const char *name;
    int engine;
};
const SignalType TYPES[] = {
    {QT_TRANSLATE_NOOP("GeneratorViewModel", "Pink noise"), 0},
    {QT_TRANSLATE_NOOP("GeneratorViewModel", "White noise"), 1},
    {QT_TRANSLATE_NOOP("GeneratorViewModel", "Sine"), 2},
    {QT_TRANSLATE_NOOP("GeneratorViewModel", "Sine sweep"), 3},
    {QT_TRANSLATE_NOOP("GeneratorViewModel", "Brown noise"), 7},
    {QT_TRANSLATE_NOOP("GeneratorViewModel", "Burst"), 5},
    {QT_TRANSLATE_NOOP("GeneratorViewModel", "MLS"), 6},
    {QT_TRANSLATE_NOOP("GeneratorViewModel", "Sine burst"), 8},
};
constexpr int TYPE_COUNT = sizeof(TYPES) / sizeof(TYPES[0]);
constexpr int MORE_FROM = 4;

} // namespace

GeneratorViewModel::GeneratorViewModel(Generator &generator, Settings &settings, DeviceListViewModel &outputs,
                                       QObject *parent) :
    QObject(parent), m_generator(generator), m_settings(settings), m_devices(outputs),
    m_level(settings.generatorLevel()), m_gain(MIN_LEVEL), m_frequency(generator.frequency()),
    m_startFrequency(generator.startFrequency()), m_endFrequency(generator.endFrequency()),
    m_duration(generator.duration()), m_evenPolarity(generator.evenPolarity())
{
    m_fade.setInterval(FADE_INTERVAL);
    connect(&m_fade, &QTimer::timeout, this, &GeneratorViewModel::step);
    setType(qBound(0, settings.generatorType(), TYPE_COUNT - 1));
    m_generator.setType(engineType(m_type));
    m_generator.setGain(static_cast<float>(MIN_LEVEL));
    connect(&m_devices, &DeviceListViewModel::devicesChanged, this, &GeneratorViewModel::deviceChanged);
    connect(&m_generator, &Generator::enabledChanged, this, [this]() {
        // the engine stops itself on a device error
        if (!m_generator.getEnabled() && m_playing) {
            stop();
        }
    });
}

bool GeneratorViewModel::playing() const
{
    return m_playing;
}

bool GeneratorViewModel::fading() const
{
    return m_fade.isActive();
}

int GeneratorViewModel::type() const
{
    return m_type;
}

void GeneratorViewModel::setType(int type)
{
    if (type < 0 || type >= TYPE_COUNT || type == m_type) {
        return;
    }
    m_type = type;
    m_generator.setType(engineType(type));
    m_settings.setGeneratorType(type);
    emit typeChanged();
}

int GeneratorViewModel::engineType(int type)
{
    return type >= 0 && type < TYPE_COUNT ? TYPES[type].engine : 0;
}

QStringList GeneratorViewModel::typeNames() const
{
    QStringList names;
    for (const auto &type : TYPES) {
        names << tr(type.name);
    }
    return names;
}

int GeneratorViewModel::moreTypesFrom() const
{
    return MORE_FROM;
}

QString GeneratorViewModel::typeName() const
{
    return tr(TYPES[m_type].name);
}

QString GeneratorViewModel::playingText() const
{
    return tr("%1 playing").arg(typeName()).toUpper();
}

double GeneratorViewModel::level() const
{
    return m_level;
}

void GeneratorViewModel::setLevel(double dBFS)
{
    dBFS = qBound(MIN_LEVEL, std::round(dBFS), MAX_LEVEL);
    if (dBFS == m_level) {
        return;
    }
    m_level = dBFS;
    m_settings.setGeneratorLevel(dBFS);
    emit levelChanged();
    if (!m_playing) {
        return;
    }
    // Going down, or up while not fading: the new level now. Going up
    // during the fade: the fade continues to it.
    if (dBFS <= m_gain || !m_fade.isActive()) {
        const bool fadingIn = m_fade.isActive();
        m_fade.stop();
        applyGain(dBFS);
        emit fadingChanged();
        if (fadingIn) {
            emit fadeInFinished();
        }
    }
}

QString GeneratorViewModel::levelText() const
{
    return Format::dB(m_level);
}

double GeneratorViewModel::gain() const
{
    return m_gain;
}

void GeneratorViewModel::applyGain(double dB)
{
    m_gain = dB;
    m_generator.setGain(static_cast<float>(dB));
    emit gainChanged();
}

void GeneratorViewModel::play()
{
    if (m_playing) {
        return;
    }
    applyGain(MIN_LEVEL);
    m_playing = true;
    m_generator.setEnabled(true);
    emit playingChanged();
    if (m_level > MIN_LEVEL) {
        m_fade.start();
        emit fadingChanged();
    }
}

void GeneratorViewModel::step()
{
    const double next = std::min(m_gain + FADE_STEP, m_level);
    applyGain(next);
    if (next >= m_level) {
        m_fade.stop();
        emit fadingChanged();
        emit fadeInFinished();
    }
}

void GeneratorViewModel::stop()
{
    const bool wasFading = m_fade.isActive();
    m_fade.stop();
    m_generator.setEnabled(false);
    applyGain(MIN_LEVEL);
    if (wasFading) {
        emit fadingChanged();
    }
    if (m_playing) {
        m_playing = false;
        emit playingChanged();
    }
}

void GeneratorViewModel::toggle()
{
    m_playing ? stop() : play();
}

void GeneratorViewModel::louder(double dB)
{
    setLevel(m_level + dB);
}

void GeneratorViewModel::quieter(double dB)
{
    setLevel(m_level - dB);
}

bool GeneratorViewModel::octaveUp()
{
    const int hertz = frequency() * 2;
    if (hertz > MaxFrequency) {
        return false;
    }
    setFrequency(hertz);
    return true;
}

bool GeneratorViewModel::octaveDown()
{
    const int hertz = qRound(frequency() / 2.0);
    if (frequency() / 2.0 < MinFrequency) {
        return false;
    }
    setFrequency(hertz);
    return true;
}

int GeneratorViewModel::frequency() const
{
    return m_frequency;
}

void GeneratorViewModel::setFrequency(int hertz)
{
    if (m_frequency == hertz) {
        return;
    }
    m_frequency = hertz;
    m_generator.setFrequency(hertz);
    emit settingsChanged();
}

int GeneratorViewModel::startFrequency() const
{
    return m_startFrequency;
}

void GeneratorViewModel::setStartFrequency(int hertz)
{
    if (m_startFrequency == hertz) {
        return;
    }
    m_startFrequency = hertz;
    m_generator.setStartFrequency(hertz);
    emit settingsChanged();
}

int GeneratorViewModel::endFrequency() const
{
    return m_endFrequency;
}

void GeneratorViewModel::setEndFrequency(int hertz)
{
    if (m_endFrequency == hertz) {
        return;
    }
    m_endFrequency = hertz;
    m_generator.setEndFrequency(hertz);
    emit settingsChanged();
}

double GeneratorViewModel::duration() const
{
    return m_duration;
}

void GeneratorViewModel::setDuration(double seconds)
{
    if (qFuzzyCompare(seconds, m_duration)) {
        return;
    }
    m_duration = seconds;
    m_generator.setDuration(static_cast<float>(seconds));
    emit settingsChanged();
}

bool GeneratorViewModel::evenPolarity() const
{
    return m_evenPolarity;
}

void GeneratorViewModel::setEvenPolarity(bool even)
{
    if (even == m_evenPolarity) {
        return;
    }
    m_evenPolarity = even;
    m_generator.setEvenPolarity(even);
    emit settingsChanged();
}

bool GeneratorViewModel::hasFrequency() const
{
    const int engine = engineType(m_type);
    return engine == 2 || engine == 8;
}

bool GeneratorViewModel::hasSweep() const
{
    return engineType(m_type) == 3;
}

QString GeneratorViewModel::deviceId() const
{
    return m_generator.deviceId();
}

void GeneratorViewModel::setDeviceId(const QString &id)
{
    if (id == deviceId()) {
        return;
    }
    m_generator.setDeviceId(id);
    emit deviceChanged();
    emit outputsChanged();
}

QStringList GeneratorViewModel::outputNames() const
{
    return m_devices.outputChannels(deviceId());
}

QList<int> GeneratorViewModel::outputChannels() const
{
    auto channels = m_generator.channels().values();
    std::sort(channels.begin(), channels.end());
    return channels;
}

void GeneratorViewModel::setOutputChannels(const QList<int> &channels)
{
    if (channels == outputChannels()) {
        return;
    }
    m_generator.setChannels(QSet<int>(channels.cbegin(), channels.cend()));
    emit outputsChanged();
}

QVariantList GeneratorViewModel::outputs() const
{
    const auto channels = m_generator.channels();
    QVariantList list;
    for (int i = 0; i < outputNames().size(); ++i) {
        list << channels.contains(i);
    }
    return list;
}

void GeneratorViewModel::setOutputs(const QVariantList &outputs)
{
    QList<int> channels;
    for (int i = 0; i < outputs.size(); ++i) {
        if (outputs.at(i).toBool()) {
            channels << i;
        }
    }
    setOutputChannels(channels);
}
