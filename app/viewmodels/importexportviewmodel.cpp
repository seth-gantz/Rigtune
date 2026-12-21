// SPDX-License-Identifier: GPL-3.0-or-later
#include "importexportviewmodel.h"

#include <cmath>

#include <QFileInfo>
#include <QVariantMap>

#include "persistence/importfile.h"
#include "source/sourcelist.h"
#include "source/stored.h"
#include "tracesviewmodel.h"

namespace {

constexpr float MAX_RATE = 768000;

bool finite(const Complex &value)
{
    return std::isfinite(value.real) && std::isfinite(value.imag);
}

} // namespace

ImportExportViewModel::ImportExportViewModel(TracesViewModel &traces, QObject *parent)
    : QObject(parent), m_traces(traces)
{
}

int ImportExportViewModel::importFile(const QUrl &file)
{
    const auto path = file.toLocalFile();
    const auto guess = ImportFile::guess(path);
    const auto name = QFileInfo(path).fileName();
    if (!guess.problem.isEmpty()) {
        qWarning("import %s: %s", qPrintable(path), qPrintable(guess.problem));
        emit message(guess.kind == ImportFile::Kind::Wav
                         ? tr("%1 isn't a WAV file the app can read. It reads PCM of 16, 24 or 32 bits and "
                              "32-bit float.")
                               .arg(name)
                         : tr("%1 isn't a transfer function or impulse response file, or it is damaged.").arg(name));
        return -1;
    }
    switch (guess.kind) {
    case ImportFile::Kind::Unclear: {
        QVariantList preview;
        for (const auto &row : guess.preview) {
            preview << QVariant(row);
        }
        emit askColumns(file, preview, guess.columns);
        return -1;
    }
    case ImportFile::Kind::Transfer:
        return importAs(file, Transfer);
    case ImportFile::Kind::Impulse:
        return importAs(file, Impulse);
    case ImportFile::Kind::Wav:
        break;
    }
    // the header is checked (ImportFile::checkWav)
    auto read = SourceList::readWav(file);
    const auto problem = read ? check(*read, true) : QStringLiteral("can't be read");
    if (!problem.isEmpty()) {
        qWarning("import %s: %s", qPrintable(path), qPrintable(problem));
        emit message(tr("%1 isn't a transfer function or impulse response file, or it is damaged.").arg(name));
        return -1;
    }
    return m_traces.addImported(Shared::Source{read});
}

int ImportExportViewModel::importAs(const QUrl &file, int kind)
{
    const auto path = file.toLocalFile();
    const auto name = QFileInfo(path).fileName();
    const auto guess = ImportFile::guess(path);
    if (!guess.problem.isEmpty() || guess.kind == ImportFile::Kind::Wav || (kind != Transfer && kind != Impulse)) {
        qWarning("import %s: %s", qPrintable(path), qPrintable(guess.problem));
        emit message(tr("%1 isn't a transfer function or impulse response file, or it is damaged.").arg(name));
        return -1;
    }
    const bool impulse = kind == Impulse;
    auto read = impulse ? SourceList::readImpulse(file, guess.separator)
                        : SourceList::readTransfer(file, guess.separator);
    const auto problem = read ? check(*read, impulse) : QStringLiteral("can't be read");
    if (!problem.isEmpty()) {
        qWarning("import %s: %s", qPrintable(path), qPrintable(problem));
        emit message(tr("%1 isn't a transfer function or impulse response file, or it is damaged.").arg(name));
        return -1;
    }
    return m_traces.addImported(Shared::Source{read});
}

QString ImportExportViewModel::check(const Stored &stored, bool impulse)
{
    // the values as read, before a snapshot's gain, delay or polarity
    const auto &data = static_cast<const Abstract::Data &>(stored);
    if (impulse) {
        if (data.timeDomainSize() < 3) {
            return QStringLiteral("%1 samples, fewer than three").arg(data.timeDomainSize());
        }
        for (unsigned int i = 0; i < data.timeDomainSize(); ++i) {
            if (!std::isfinite(data.Abstract::Data::impulseTime(i))
                || !std::isfinite(data.Abstract::Data::impulseValue(i))) {
                return QStringLiteral("sample %1 isn't a number").arg(i);
            }
        }
        return {};
    }
    if (data.frequencyDomainSize() == 0) {
        return QStringLiteral("no data");
    }
    for (unsigned int i = 0; i < data.frequencyDomainSize(); ++i) {
        const float frequency = data.frequency(i);
        if (!std::isfinite(frequency) || frequency < 0) {
            return QStringLiteral("a frequency of %1 Hz in row %2").arg(frequency).arg(i);
        }
        if (!std::isfinite(data.Abstract::Data::module(i)) || !std::isfinite(data.Abstract::Data::magnitudeRaw(i))
            || !finite(data.Abstract::Data::phase(i)) || !std::isfinite(data.Abstract::Data::coherence(i))) {
            return QStringLiteral("row %1 (%2 Hz) holds a value that isn't a number").arg(i).arg(frequency);
        }
    }
    return {};
}

int ImportExportViewModel::wavRate(const Stored &stored)
{
    const auto &data = static_cast<const Abstract::Data &>(stored);
    if (data.timeDomainSize() < 3) {
        return 0;
    }
    // Stored::saveWAV(), in its own types; it divides by the step
    const float step = std::abs(data.Abstract::Data::impulseTime(1) - data.Abstract::Data::impulseTime(2));
    if (!(step > 0) || !std::isfinite(step)) {
        return 0;
    }
    const float rate = std::round(10 / step) * 100;
    return std::isfinite(rate) && rate >= 1 && rate <= MAX_RATE ? static_cast<int>(rate) : 0;
}

Stored *ImportExportViewModel::stored(int row) const
{
    return dynamic_cast<Stored *>(m_traces.source(row).get());
}

QVariantList ImportExportViewModel::exportFormats(int row) const
{
    const auto *snapshot = stored(row);
    if (!snapshot) {
        return {};
    }
    auto format = [](const QString &suffix, const QString &filter) {
        return QVariantMap{{QStringLiteral("suffix"), suffix}, {QStringLiteral("filter"), filter}};
    };
    // Names the file format, as D15 allows.
    QVariantList formats{format(QStringLiteral("osm"), tr("Snapshot, OSM 1.5 format (*.osm)"))};
    if (snapshot->frequencyDomainSize() > 0) {
        formats << format(QStringLiteral("cal"), tr("Calibration file, 1/12 octave (*.cal)"))
                << format(QStringLiteral("txt"), tr("Text, tab-separated (*.txt)"))
                << format(QStringLiteral("csv"), tr("CSV, comma-separated (*.csv)"))
                << format(QStringLiteral("frd"), tr("FRD, for crossover and EQ software (*.frd)"));
    }
    if (wavRate(*snapshot) > 0) {
        formats << format(QStringLiteral("wav"), tr("Impulse response, WAV (*.wav)"));
    }
    return formats;
}

bool ImportExportViewModel::exportSnapshot(int row, const QUrl &file, const QString &suffix)
{
    const auto *snapshot = stored(row);
    if (!snapshot || file.isEmpty()) {
        return false;
    }
    QStringList suffixes;
    for (const auto &format : exportFormats(row)) {
        suffixes << format.toMap().value(QStringLiteral("suffix")).toString();
    }
    auto path = file.toLocalFile();
    auto format = QFileInfo(path).suffix().toLower();
    if (!suffixes.contains(format)) {
        if (!suffixes.contains(suffix)) {
            return false;
        }
        format = suffix;
        path += QLatin1Char('.') + suffix;
    }
    const auto url = QUrl::fromLocalFile(path);
    bool written = false;
    if (format == QLatin1String("osm")) {
        written = snapshot->save(url);
    } else if (format == QLatin1String("cal")) {
        written = snapshot->saveCal(url);
    } else if (format == QLatin1String("txt")) {
        written = snapshot->saveTXT(url);
    } else if (format == QLatin1String("csv")) {
        written = snapshot->saveCSV(url);
    } else if (format == QLatin1String("frd")) {
        written = snapshot->saveFRD(url);
    } else if (format == QLatin1String("wav")) {
        written = snapshot->saveWAV(url);
    }
    if (!written) {
        emit message(tr("Couldn't write %1.").arg(QFileInfo(path).fileName()));
    }
    return written;
}

void ImportExportViewModel::imageWritten(const QUrl &file, bool written)
{
    if (!written) {
        emit message(tr("Couldn't write %1.").arg(QFileInfo(file.toLocalFile()).fileName()));
    }
}
