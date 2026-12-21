// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_SETUPTHRESHOLDS_H
#define APP_SETUPTHRESHOLDS_H

#include <QString>

// The Setup assistant's level check (DESIGN.md §6.3, D18): every threshold
// in one place, and the table's rows as functions, checked first match per
// row. Levels are dBFS from the input monitor: `peak` is the largest
// sample of the last second, `slow` the 1 s RMS (D42); -inf means silence.
namespace SetupThresholds {

constexpr double CLIP = -0.1;               // peak, latched (§5.8)
constexpr double REFERENCE_SILENT = -60;    // peak below: no signal on the reference
constexpr double HOT = -3;                  // peak above: very hot
// Mic RMS with the signal on, above the room noise's RMS, in dB:
constexpr double MIC_UNHEARD = 3;           // less: the mic doesn't hear the signal
constexpr double MIC_QUIET = 10;            // less: too quiet
constexpr double MIC_USABLE = 20;           // less: usable; this or more: good

// The quietest level a meter shows (InputMonitor's floor, D42). A room
// noise of -inf counts as this, so "above the room noise" stays finite.
constexpr double FLOOR = -160;

// How long Setup listens to the room before the signal starts (§6.3).
constexpr int ROOM_NOISE_MS = 2000;

enum class Status { Good, Warning, Error };

struct Verdict {
    Status status = Status::Good;
    QString text;

    bool operator==(const Verdict &other) const
    {
        return status == other.status && text == other.text;
    }
};

// The words in the messages: the reference input ("In 2"), the output the
// loopback cable starts at ("Out 1"), and the mic input ("In 1").
Verdict reference(double peak, bool clipped, const QString &output, const QString &referenceInput);
Verdict mic(double peak, double slow, double roomNoise, bool clipped, const QString &micInput);

// The mic's slow RMS above the room noise, in dB (-inf for a silent mic).
double aboveRoomNoise(double slow, double roomNoise);

} // namespace SetupThresholds

#endif // APP_SETUPTHRESHOLDS_H
