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
#ifndef AUDIO_MACOS_H
#define AUDIO_MACOS_H

#include <mutex>

#include <QMap>

#include "../plugin.h"

namespace audio {

class CoreaudioPlugin : public Plugin
{
    Q_OBJECT

public:
    CoreaudioPlugin();
    ~CoreaudioPlugin();

    QString name() const override;
    DeviceInfo::List getDeviceInfoList() const override;
    DeviceInfo::Id defaultDeviceId(const Direction &mode) const override;

    Format deviceFormat(const DeviceInfo::Id &id, const Direction &mode) const override;
    Stream *open(const DeviceInfo::Id &id, const Direction &mode, const Format &format, QIODevice *endpoint) override;

    // Sets the device's nominal rate, which is the rate for every app.
    // Core Audio applies it shortly after; streams opened meanwhile already
    // ask for the new rate (deviceFormat()).
    bool canSetSampleRate(const DeviceInfo::Id &id) const override;
    bool setSampleRate(const DeviceInfo::Id &id, unsigned int rate) override;

signals:
    void stopStreams(QPrivateSignal);

private:
    unsigned int getDeviceDefaultSampleRate(const int &deviceID) const;
    QList<unsigned int> getDeviceSampleRates(const int &deviceID) const;
    unsigned int getDeviceBufferSize(const int &deviceID) const;

    mutable std::mutex m_ratesMutex;
    QMap<DeviceInfo::Id, unsigned int> m_rates;     // asked for with setSampleRate()
    unsigned int getDeviceChannelCount(const int &deviceID, const Direction &direction) const;
    QStringList getDeviceChannelNames(const int &deviceID, const Direction &direction) const;
};

} // namespace audio

#endif // AUDIO_MACOS_H
