// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TESTS_NAMEDPLUGIN_H
#define TESTS_NAMEDPLUGIN_H

#include "audio/plugins/simulated.h"

// A second audio backend for the tests of the Driver choice (DESIGN.md
// §6.1): one interface with the simulated one's inputs, under another
// backend name and device ID. It only lists; opening it gives no stream.
class NamedPlugin : public audio::SimulatedPlugin
{
public:
    NamedPlugin(const QString &name, const QString &id) : m_name(name), m_id(id) {}

    QString name() const override
    {
        return m_name;
    }
    audio::DeviceInfo::List getDeviceInfoList() const override
    {
        audio::DeviceInfo device(m_id, m_name);
        device.setName(m_name + QStringLiteral(" interface"));
        device.setInputChannels(SimulatedPlugin::getDeviceInfoList().value(0).inputChannels());
        device.setDefaultSampleRate(48000);
        return {device};
    }

private:
    QString m_name;
    QString m_id;
};

#endif // TESTS_NAMEDPLUGIN_H
