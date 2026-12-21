// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_IMPORTFILE_H
#define APP_IMPORTFILE_H

#include <QList>
#include <QString>
#include <QStringList>

// File ▸ Import (DESIGN.md §15, D70): transfer functions and impulse
// responses in text and WAV files. The engine reads them as OSM 1.5 did
// (SourceList::readTransfer(), readImpulse() and readWav()); this is what
// the app adds around it:
//
// * which kind a text file holds, and how its columns are separated, from
//   its extension and content. OSM asked for both through the file
//   dialog's filter, with the separator fixed by the extension (a tab for
//   txt, a comma for csv);
// * the checks a WAV file needs before the engine reads it: the engine
//   reads its header without them, and a truncated file then never ends,
//   a sample size it has no case for is undefined behaviour, and a block
//   smaller than a sample reads past its buffer (tst_import).
namespace ImportFile {

enum class Kind {
    Unclear,    // two evenly spaced columns: ask which is which
    Transfer,   // frequency, magnitude (dB), phase (°), coherence
    Impulse,    // time (ms), amplitude
    Wav         // an impulse response in a WAV file
};

struct Guess {
    Kind kind = Kind::Unclear;
    QString separator;            // text files: what the engine splits lines at
    QList<QStringList> preview;   // the first data rows, fields trimmed
    int columns = 0;              // numbers in most data rows
    QString problem;              // why the file can't be imported, for the log
};

// Files larger than this are refused before anything reads them.
constexpr qint64 MAX_BYTES = 64 * 1024 * 1024;
constexpr int PREVIEW_ROWS = 6;

// The kind of `path` and its separator; `problem` is set if it can't be
// imported (it can't be opened, it is too large, no line holds two
// numbers, or a WAV file fails checkWav()).
Guess guess(const QString &path);

// Empty if the engine reads the WAV file at `path` safely, otherwise why
// not, for the log: a RIFF WAVE file whose 16-byte "fmt " chunk comes
// before its "data" chunk, PCM of 16, 24 or 32 bits or 32-bit float, a
// block of channels × sample size, 1 Hz to 768 kHz, and at least three
// frames of data, all of them in the file.
QString checkWav(const QString &path);

} // namespace ImportFile

#endif // APP_IMPORTFILE_H
