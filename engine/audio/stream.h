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
#ifndef AUDIO_STREAM_H
#define AUDIO_STREAM_H

#include <atomic>
#include <QObject>
#include "format.h"

namespace audio {

class Stream : public QObject
{
    Q_OBJECT

public:
    Stream(const Format &format);

    void close();
    Format format() const;
    bool active() const;
    void setSampleRate(unsigned int sampleRate);

    size_t depth() const;
    void setDepth(const size_t &depth);

    // Frames per period of the device's own I/O, as the backend reports
    // it (ALSA's period, CoreAudio's I/O buffer, WASAPI's device period,
    // ASIO's buffer); 0 where it cannot tell. For display (DESIGN.md
    // §5.8), not for processing.
    unsigned int bufferSize() const;
    void setBufferSize(unsigned int frames);

signals:
    void closeMe();
    void sampleRateChanged();

private:
    Format m_format;
    std::atomic<bool> m_active;
    size_t m_depth;
    std::atomic<unsigned int> m_bufferSize;
};

} // namespace audio

#endif // AUDIO_STREAM_H
