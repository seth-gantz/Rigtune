// SPDX-License-Identifier: GPL-3.0-or-later
//
// A stand-in for audio::Client, linked instead of src/audio/client.cpp so that
// a Measurement can be fed recorded signals without an audio device and
// without changing any file under src/ (or engine/). It defines the public
// members declared in audio/client.h; the private helpers (initPlugins,
// refreshDeviceList, plugin, pluginForDevice) are never called and so are not
// defined.
//
// openInput() returns a Stream that never delivers audio: the runner calls
// Measurement::writeData() itself. openOutput() fails, so the generator never
// plays.

#include "fakeclient.h"

#include "audio/client.h"
#include "audio/stream.h"

namespace {

const audio::DeviceInfo::Id kDeviceId = QStringLiteral("offline-input");
const QString kDeviceName = QStringLiteral("Offline input");

unsigned int g_sampleRate = 48000;
unsigned int g_channelCount = 2;

} // namespace

namespace offline {

void setInputFormat(unsigned int sampleRate, unsigned int channelCount)
{
    g_sampleRate = sampleRate;
    g_channelCount = channelCount;
}

} // namespace offline

namespace audio {

#ifdef OFFLINE_RUNNER_SINGLETONS
// tests-ci and v2 before the engine Context (ARCHITECTURE T23): the client
// is a singleton with static helpers.
QSharedPointer<Client> Client::m_instance;

QSharedPointer<Client> Client::getInstance()
{
    if (!m_instance) {
        m_instance = QSharedPointer<Client>(new Client());
    }
    return m_instance;
}

DeviceInfo::Id Client::defaultInputDeviceId()
{
    return kDeviceId;
}

DeviceInfo::Id Client::defaultOutputDeviceId()
{
    return kDeviceId;
}

Client::Client() : QObject(), m_plugins(), m_deviceList()
#else
Client::Client(QObject *parent) : QObject(parent), m_plugins(), m_deviceList()
#endif
{
    DeviceInfo device(kDeviceId, QStringLiteral("Offline"));
    device.setName(kDeviceName);
    device.setInputChannels({QStringLiteral("1"), QStringLiteral("2")});
    device.setDefaultSampleRate(g_sampleRate);
    m_deviceList << device;
}

DeviceInfo::List Client::getDeviceList() const
{
    return m_deviceList;
}

DeviceInfo::Id Client::defaultDeviceId(const Plugin::Direction &) const
{
    return kDeviceId;
}

bool Client::isDevicePresent(const DeviceInfo::Id &id) const
{
    return id == kDeviceId;
}

QString Client::deviceName(const DeviceInfo::Id &id) const
{
    return id == kDeviceId ? kDeviceName : QString();
}

DeviceInfo::Id Client::deviceIdByName(const QString &name, const Plugin::Direction) const
{
    return name == kDeviceName ? kDeviceId : DeviceInfo::Id();
}

Format Client::deviceOutputFormat(const DeviceInfo::Id &) const
{
    Format format;
    format.sampleRate = g_sampleRate;
    format.channelCount = 2;
    return format;
}

Stream *Client::openOutput(const DeviceInfo::Id &, QIODevice *, const Format &)
{
    return nullptr;
}

Format Client::deviceInputFormat(const DeviceInfo::Id &) const
{
    Format format;
    format.sampleRate = g_sampleRate;
    format.channelCount = g_channelCount;
    return format;
}

Stream *Client::openInput(const DeviceInfo::Id &, QIODevice *, const Format &format)
{
    // Measurement never deletes its stream: the plugins do, when the stream
    // emits closeMe (~Measurement closes it through setActive(false)). Do it
    // as the CoreAudio plugin does, so LeakSanitizer sees the runner clean.
    // Not deleteLater(): this runs in a std::async thread with no event loop.
    auto *stream = new Stream(format);
    QObject::connect(stream, &Stream::closeMe, stream, [stream]() {
        delete stream;
    }, Qt::DirectConnection);
    return stream;
}

} // namespace audio
