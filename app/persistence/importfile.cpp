// SPDX-License-Identifier: GPL-3.0-or-later
#include "importfile.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <map>

namespace ImportFile {

namespace {

// SourceList::readTransfer() reads lines into a buffer of this size, so a
// longer line is read as several.
constexpr int LINE = 1024;
// a WAV file's sample rate, as the app's other checks (OsmFile)
constexpr qint64 MAX_RATE = 768000;
constexpr int MIN_FRAMES = 3;

// A field as the engine reads it: "*" is 0, a decimal comma a point.
float number(QString field, bool *ok)
{
    return field.replace(QLatin1Char('*'), QLatin1Char('0')).replace(QLatin1Char(','), QLatin1Char('.')).toFloat(ok);
}

// A row the engine keeps in a transfer function: two fields or more, and
// the first two numbers (the first without the "*" rule; it never meets
// one in practice, and a "*" frequency is no data either way).
bool isDataRow(const QStringList &fields)
{
    if (fields.size() < 2) {
        return false;
    }
    bool frequency = false, magnitude = false;
    QString first = fields.at(0);
    first.replace(QLatin1Char(','), QLatin1Char('.')).toFloat(&frequency);
    number(fields.at(1), &magnitude);
    return frequency && magnitude;
}

// How many fields lead the row as numbers ("*" counts).
int numbersIn(const QStringList &fields)
{
    int count = 0;
    for (const auto &field : fields) {
        bool ok = false;
        number(field, &ok);
        if (!ok) {
            break;
        }
        ++count;
    }
    return count;
}

// A header naming the columns: "Freq(Hz) SPL(dB) Phase", "Time (ms)".
Kind kindOfHeader(const QString &line)
{
    static const QRegularExpression transfer(QStringLiteral(R"(\b(freq\w*|k?hz)\b)"),
                                             QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression impulse(QStringLiteral(R"(\b(time|ms|msec|sec|seconds?|samples?)\b)"),
                                            QRegularExpression::CaseInsensitiveOption);
    const bool isTransfer = transfer.match(line).hasMatch();
    const bool isImpulse = impulse.match(line).hasMatch();
    if (isTransfer != isImpulse) {
        return isTransfer ? Kind::Transfer : Kind::Impulse;
    }
    return Kind::Unclear;
}

// Steps within 1 % of their mean: a time axis, or FFT bins.
bool evenlySpaced(const std::vector<float> &values)
{
    if (values.size() < 3) {
        return false;
    }
    const double mean = (double(values.back()) - values.front()) / double(values.size() - 1);
    if (!(mean > 0)) {
        return false;
    }
    for (size_t i = 1; i < values.size(); ++i) {
        if (std::abs(double(values[i]) - values[i - 1] - mean) > 0.01 * mean) {
            return false;
        }
    }
    return true;
}

template<typename T> bool readValue(QFile &file, T *value)
{
    T raw;
    if (file.read(reinterpret_cast<char *>(&raw), sizeof(T)) != sizeof(T)) {
        return false;
    }
    *value = qFromLittleEndian(raw);
    return true;
}

} // namespace

Guess guess(const QString &path)
{
    Guess guess;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        guess.problem = QStringLiteral("can't be opened: %1").arg(file.errorString());
        return guess;
    }
    if (file.size() > MAX_BYTES) {
        guess.problem = QStringLiteral("larger than %1 MiB").arg(MAX_BYTES / 1024 / 1024);
        return guess;
    }
    const auto suffix = QFileInfo(path).suffix().toLower();
    if (suffix == QLatin1String("wav")) {
        guess.kind = Kind::Wav;
        guess.problem = checkWav(path);
        return guess;
    }

    // the lines as the engine reads them
    QStringList lines;
    char line[LINE];
    while (file.readLine(line, LINE) > 0) {
        lines << QString(line);
    }

    // The separator most rows read with, the extension's first (the
    // engine's: a comma for csv, else a tab).
    QStringList separators{suffix == QLatin1String("csv") ? QStringLiteral(",") : QStringLiteral("\t")};
    for (const auto *candidate : {"\t", ";", ",", " "}) {
        if (!separators.contains(QLatin1String(candidate))) {
            separators << QLatin1String(candidate);
        }
    }
    int best = 0;
    for (const auto &separator : separators) {
        const auto rows = std::count_if(lines.cbegin(), lines.cend(), [&separator](const QString &text) {
            return isDataRow(text.split(separator));
        });
        if (rows > best) {
            best = static_cast<int>(rows);
            guess.separator = separator;
        }
    }
    if (best == 0) {
        guess.problem = QStringLiteral("no line holds two numbers");
        return guess;
    }

    QString header;
    bool data = false;
    std::vector<float> first;
    std::map<int, int> widths;
    for (const auto &text : lines) {
        const auto fields = text.split(guess.separator);
        if (!isDataRow(fields)) {
            if (!data && !text.trimmed().isEmpty()) {
                header = text.trimmed();
            }
            continue;
        }
        data = true;
        bool ok = false;
        first.push_back(number(fields.at(0), &ok));
        ++widths[numbersIn(fields)];
        if (guess.preview.size() < PREVIEW_ROWS) {
            QStringList row;
            for (const auto &field : fields) {
                if (!field.trimmed().isEmpty()) {
                    row << field.trimmed();
                }
            }
            guess.preview << row;
        }
    }
    guess.columns = std::max_element(widths.cbegin(), widths.cend(), [](const auto &a, const auto &b) {
                        return a.second < b.second;
                    })->first;
    for (auto &row : guess.preview) {
        row = row.mid(0, std::min(guess.columns, 4));
    }

    // Which kind: the extension, a header naming the columns, then the
    // numbers. An impulse has negative times, or two columns evenly
    // spaced from zero, which FFT bins are too: only then ask.
    if (suffix == QLatin1String("cal")) {
        guess.kind = Kind::Transfer;
    } else if (const auto named = kindOfHeader(header); named != Kind::Unclear) {
        guess.kind = named;
    } else if (std::any_of(first.cbegin(), first.cend(), [](float value) { return value < 0; })) {
        guess.kind = Kind::Impulse;
    } else if (guess.columns >= 3 || !evenlySpaced(first)) {
        guess.kind = Kind::Transfer;
    } else {
        guess.kind = Kind::Unclear;
    }
    return guess;
}

QString checkWav(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QStringLiteral("can't be opened: %1").arg(file.errorString());
    }
    char riff[4], wave[4];
    quint32 riffSize = 0;
    if (file.read(riff, 4) != 4 || !readValue(file, &riffSize) || file.read(wave, 4) != 4
        || qstrncmp(riff, "RIFF", 4) != 0 || qstrncmp(wave, "WAVE", 4) != 0) {
        return QStringLiteral("not a RIFF WAVE file");
    }

    // the chunks as WavFile::load() walks them, up to "data"
    bool format = false;
    quint16 audioFormat = 0, channels = 0, blockAlign = 0, bits = 0;
    quint32 sampleRate = 0, byteRate = 0;
    char id[4];
    quint32 size = 0;
    for (;;) {
        if (file.read(id, 4) != 4 || !readValue(file, &size)) {
            return QStringLiteral("no data chunk");
        }
        if (qstrncmp(id, "fmt ", 4) == 0) {
            // WavFile reads 16 bytes of it, whatever its size, and goes on
            // from there
            if (size != 16) {
                return QStringLiteral("a format chunk of %1 bytes, not 16").arg(size);
            }
            if (!readValue(file, &audioFormat) || !readValue(file, &channels) || !readValue(file, &sampleRate)
                || !readValue(file, &byteRate) || !readValue(file, &blockAlign) || !readValue(file, &bits)) {
                return QStringLiteral("a short format chunk");
            }
            format = true;
        } else if (qstrncmp(id, "data", 4) == 0) {
            break;
        } else if (!file.seek(file.pos() + size)) {
            return QStringLiteral("no data chunk");
        }
    }
    if (!format) {
        return QStringLiteral("the data chunk comes before a format chunk");
    }
    const bool pcm = audioFormat == 1 && (bits == 16 || bits == 24 || bits == 32);
    const bool floats = audioFormat == 3 && bits == 32;
    if (!pcm && !floats) {
        return QStringLiteral("format %1 with %2-bit samples, not PCM of 16, 24 or 32 bits or 32-bit float")
            .arg(audioFormat)
            .arg(bits);
    }
    if (channels < 1 || blockAlign != channels * (bits / 8)) {
        return QStringLiteral("%1 channels in blocks of %2 bytes").arg(channels).arg(blockAlign);
    }
    if (sampleRate < 1 || sampleRate > MAX_RATE) {
        return QStringLiteral("a sample rate of %1 Hz").arg(sampleRate);
    }
    if (size > file.size() - file.pos()) {
        return QStringLiteral("%1 bytes of data, %2 in the file").arg(size).arg(file.size() - file.pos());
    }
    if (size / blockAlign < MIN_FRAMES) {
        return QStringLiteral("%1 frames of data, fewer than %2").arg(size / blockAlign).arg(MIN_FRAMES);
    }
    return {};
}

} // namespace ImportFile
