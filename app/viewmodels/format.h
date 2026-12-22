// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_FORMAT_H
#define APP_FORMAT_H

#include <QString>

// Numbers for the interface, written as DESIGN.md writes them (D41): the
// minus sign U+2212, no "−0.0", units always shown (§18.1).
namespace Format {

QString number(double value, int decimals);
QString dB(double value, int decimals = 0, const QString &unit = QStringLiteral("dBFS"));   // "−∞ dBFS" below −150
QString sampleRate(unsigned int rate);   // "48 kHz", "44.1 kHz"
QString frequency(double hertz);         // "2.9 Hz", "1.25 kHz"
QString spokenFrequency(double hertz);   // "2.9 hertz", "1.25 kilohertz", for a screen reader (§17.2)

} // namespace Format

#endif // APP_FORMAT_H
