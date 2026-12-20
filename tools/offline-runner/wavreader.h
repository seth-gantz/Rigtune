// SPDX-License-Identifier: GPL-3.0-or-later
//
// Minimal reader for the runner's input signals: RIFF/WAVE, 32-bit IEEE float
// (format tag 3, or WAVE_FORMAT_EXTENSIBLE with the float sub-format). Kept
// separate from src/common/wavfile so the runner's input path does not depend
// on code that the port may change.

#ifndef OFFLINE_RUNNER_WAVREADER_H
#define OFFLINE_RUNNER_WAVREADER_H

#include <QString>
#include <vector>

namespace offline {

struct Wav {
    unsigned int sampleRate = 0;
    unsigned int channelCount = 0;
    std::vector<float> samples; //!< interleaved

    size_t frames() const
    {
        return channelCount ? samples.size() / channelCount : 0;
    }
};

//! Returns false and sets \a error when the file is missing or not 32-bit float.
bool readWav(const QString &path, Wav &wav, QString &error);

} // namespace offline

#endif // OFFLINE_RUNNER_WAVREADER_H
