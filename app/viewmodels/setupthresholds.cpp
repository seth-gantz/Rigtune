// SPDX-License-Identifier: GPL-3.0-or-later
#include "setupthresholds.h"

#include <QCoreApplication>
#include <QtMath>

#include <cmath>

namespace SetupThresholds {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("SetupThresholds", text);
}

Verdict clipping()
{
    return {Status::Error, tr("Clipping. Turn down the input gain on your interface.")};
}

} // namespace

double aboveRoomNoise(double slow, double roomNoise)
{
    if (std::isnan(slow) || slow <= FLOOR) {
        return -std::numeric_limits<double>::infinity();
    }
    return slow - (std::isnan(roomNoise) ? FLOOR : std::max(roomNoise, FLOOR));
}

Verdict reference(double peak, bool clipped, const QString &output, const QString &referenceInput)
{
    if (clipped || peak >= CLIP) {
        return clipping();
    }
    if (!(peak >= REFERENCE_SILENT)) {   // also -inf and NaN
        return {Status::Error, tr("No signal on the reference input. Check the loopback cable from %1 to %2.")
                                   .arg(output, referenceInput)};
    }
    if (peak > HOT) {
        return {Status::Warning, tr("The reference is very hot. Turn down its input gain a little.")};
    }
    return {Status::Good, tr("Good")};
}

Verdict mic(double peak, double slow, double roomNoise, bool clipped, const QString &micInput)
{
    if (clipped || peak >= CLIP) {
        return clipping();
    }
    const double above = aboveRoomNoise(slow, roomNoise);
    if (above < MIC_UNHEARD) {
        return {Status::Error, tr("The mic doesn't hear the test signal. Is the amp on? Is the mic plugged into "
                                  "%1, with phantom power if it needs it?")
                                   .arg(micInput)};
    }
    if (above < MIC_QUIET) {
        return {Status::Warning, tr("Too quiet. Turn up the test signal or the amp, or move the mic closer.")};
    }
    if (above < MIC_USABLE) {
        return {Status::Warning, tr("Usable, but louder gives cleaner results.")};
    }
    if (peak >= HOT) {
        // Not in the table: loud enough, but close to clipping (D48).
        return {Status::Warning, tr("The mic is very hot. Turn down its input gain a little.")};
    }
    return {Status::Good, tr("Good — %1 dB above the room noise.").arg(qRound(above))};
}

} // namespace SetupThresholds
