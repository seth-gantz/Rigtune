// SPDX-License-Identifier: GPL-3.0-or-later
//
// Controls for the fake audio::Client that the offline runner links in place
// of the real one (src/audio/client.cpp and its platform plugins). The fake
// client offers a single input device whose format the runner sets before it
// creates a Measurement. Nothing here touches the measurement math.

#ifndef OFFLINE_RUNNER_FAKECLIENT_H
#define OFFLINE_RUNNER_FAKECLIENT_H

namespace offline {

//! Format reported for the one fake input device. Set before a Measurement
//! is constructed: Measurement reads it in updateAudio(), called from its
//! constructor.
void setInputFormat(unsigned int sampleRate, unsigned int channelCount);

} // namespace offline

#endif // OFFLINE_RUNNER_FAKECLIENT_H
