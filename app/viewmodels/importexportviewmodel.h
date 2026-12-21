// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef IMPORTEXPORTVIEWMODEL_H
#define IMPORTEXPORTVIEWMODEL_H

#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Stored;
class TracesViewModel;

// File ▸ Import and Export ▸ Snapshot and Plot image (DESIGN.md §15, D70).
//
// Import reads a transfer function or an impulse response as OSM 1.5 did
// (the engine's SourceList::readTransfer(), readImpulse() and readWav())
// into a snapshot, after ImportFile has said which kind the file holds
// and checked a WAV file's header. What the engine read is checked too:
// values the plots can't show (not numbers, negative frequencies) and
// impulses of fewer than three samples are refused. Adding it is an
// "Add 'name'" undo step.
//
// Export writes a snapshot in the formats OSM offered, those it has data
// for: osm always, cal, txt, csv and frd with a frequency response, wav
// with an impulse response whose sample rate the engine can work out.
class ImportExportViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

public:
    enum Kind { Unclear, Transfer, Impulse };
    Q_ENUM(Kind)

    explicit ImportExportViewModel(TracesViewModel &traces, QObject *parent = nullptr);

    // The new trace's row, or -1: refused (message), or its columns are
    // unclear (askColumns, then importAs).
    Q_INVOKABLE int importFile(const QUrl &file);
    Q_INVOKABLE int importAs(const QUrl &file, int kind);

    // {suffix, filter} for each format the snapshot at `row` can be written
    // in, OSM's order; empty for anything but a snapshot.
    Q_INVOKABLE QVariantList exportFormats(int row) const;
    // Writes it as `file`'s suffix, if that is one of its formats, else as
    // `suffix`, added to the name.
    Q_INVOKABLE bool exportSnapshot(int row, const QUrl &file, const QString &suffix);
    // The plot image is grabbed and written in QML; a failure is said here.
    Q_INVOKABLE void imageWritten(const QUrl &file, bool written);

    // Why the engine's reading can't be added, for the log; empty if it can.
    static QString check(const Stored &stored, bool impulse);
    // The sample rate Stored::saveWAV() writes, as it works it out; 0 if it
    // can't (fewer than three samples, or a rate outside 1 Hz to 768 kHz).
    static int wavRate(const Stored &stored);

signals:
    void askColumns(const QUrl &file, const QVariantList &preview, int columns);
    void message(const QString &text);

private:
    Stored *stored(int row) const;

    TracesViewModel &m_traces;
};

#endif // IMPORTEXPORTVIEWMODEL_H
