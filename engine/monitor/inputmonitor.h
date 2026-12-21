// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef ENGINE_INPUTMONITOR_H
#define ENGINE_INPUTMONITOR_H

#include <limits>
#include <memory>

#include <QList>
#include <QObject>
#include <QPointer>

#include "audio/deviceinfo.h"
#include "audio/format.h"
#include "audio/stream.h"

namespace audio {
class Client;
}

namespace engine {

// Levels of every channel of one input device, without a Measurement: for
// the Setup assistant's channel and level steps (DESIGN.md §6) and the
// status bar's clip light (§5.8).
//
// Each channel keeps two Z-weighted meters, Fast (125 ms) and Slow (1 s),
// the same Meter class the Measurements use, and a clip latch. The audio
// thread feeds them under a mutex; level() takes a snapshot from any
// thread.
class InputMonitor : public QObject
{
    Q_OBJECT

public:
    // Levels in dB relative to full scale. -inf means no signal (or no
    // samples yet).
    struct Level {
        double fast = -std::numeric_limits<double>::infinity();   // RMS over 125 ms
        double slow = -std::numeric_limits<double>::infinity();   // RMS over 1 s
        double peak = -std::numeric_limits<double>::infinity();   // largest sample in the last 1 s
        bool clipped = false;                                     // a sample reached the clip level since resetClip()
    };

    static constexpr double DEFAULT_CLIP_LEVEL = -0.1;   // dBFS, DESIGN.md §5.8

    explicit InputMonitor(audio::Client &client, QObject *parent = nullptr);
    ~InputMonitor() override;

    // Opens the device's input at its current format; closes any stream
    // open before. False if the device cannot be opened.
    bool open(const audio::DeviceInfo::Id &id);
    void close();

    bool isOpen() const;
    audio::DeviceInfo::Id deviceId() const;
    audio::Format format() const;   // of the open stream; invalid when closed
    unsigned int bufferSize() const;   // the open stream's (Stream::bufferSize()); 0 when closed or unknown

    Level level(unsigned int channel) const;   // a closed or missing channel reads as silence
    QList<Level> levels() const;               // every channel of the open stream

    double clipLevel() const;
    void setClipLevel(double dBFS);
    void resetClip();

signals:
    void openChanged();
    void formatChanged();

private:
    struct State;
    class Sink;

    void onSampleRateChanged();

    audio::Client &m_client;
    std::shared_ptr<State> m_state;
    std::shared_ptr<Sink> m_sink;
    QPointer<audio::Stream> m_stream;
    audio::DeviceInfo::Id m_deviceId;
};

} // namespace engine

#endif // ENGINE_INPUTMONITOR_H
