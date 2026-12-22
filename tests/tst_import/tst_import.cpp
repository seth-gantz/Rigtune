// SPDX-License-Identifier: GPL-3.0-or-later
//
// Import and export (DESIGN.md §15, D70): the engine still reads files as
// OSM 1.5 did, now that each reader returns its snapshot before the list
// adds it; the app guesses each file's kind and separator, checks WAV
// headers before the engine reads them and refuses data the plots can't
// show; an import is an undo step; a snapshot is offered the formats it
// has data for, and what the app writes comes back. No audio runs.

#include <cfloat>
#include <cmath>
#include <memory>

#include <QCoreApplication>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "persistence/importfile.h"
#include "testutil.h"
#include "source/sourcelist.h"
#include "source/stored.h"
#include "viewmodels/appviewmodel.h"
#include "viewmodels/commandregistry.h"
#include "viewmodels/importexportviewmodel.h"
#include "viewmodels/tracesviewmodel.h"
#include "viewmodels/undoviewmodel.h"

using Kind = ImportFile::Kind;
Q_DECLARE_METATYPE(ImportFile::Kind)

namespace {

// A WAV file as WavFile writes and reads one: RIFF, "fmt ", then "data".
struct Wav {
    Wav(quint16 format, quint16 channels, quint32 rate, quint16 bits, int blockAlign, quint32 fmtSize,
        const QByteArray &samples)
        : format(format), channels(channels), rate(rate), bits(bits), blockAlign(blockAlign), fmtSize(fmtSize),
          samples(samples)
    {
    }

    quint16 format;       // 1 PCM, 3 float
    quint16 channels;
    quint32 rate;
    quint16 bits;
    int blockAlign;       // -1: channels × bits / 8
    quint32 fmtSize;
    QByteArray samples;
    bool dataFirst = false;
    bool noFormat = false;
    qint64 dataSize = -1; // -1: the samples' size
    QByteArray before;    // a chunk before "fmt "

    QByteArray bytes() const
    {
        QByteArray format;
        {
            QDataStream out(&format, QIODevice::WriteOnly);
            out.setByteOrder(QDataStream::LittleEndian);
            out.writeRawData("fmt ", 4);
            out << fmtSize << this->format << channels << rate
                << quint32(rate * channels * bits / 8)
                << quint16(blockAlign < 0 ? channels * bits / 8 : blockAlign) << bits;
            for (quint32 i = 16; i < fmtSize; ++i) {
                out << quint8(0);
            }
        }
        QByteArray data;
        {
            QDataStream out(&data, QIODevice::WriteOnly);
            out.setByteOrder(QDataStream::LittleEndian);
            out.writeRawData("data", 4);
            out << quint32(dataSize < 0 ? samples.size() : dataSize);
            out.writeRawData(samples.constData(), static_cast<int>(samples.size()));
        }
        QByteArray body = "WAVE" + before;
        body += dataFirst ? data + format : (noFormat ? data : format + data);
        QByteArray file;
        QDataStream out(&file, QIODevice::WriteOnly);
        out.setByteOrder(QDataStream::LittleEndian);
        out.writeRawData("RIFF", 4);
        out << quint32(body.size());
        out.writeRawData(body.constData(), static_cast<int>(body.size()));
        return file;
    }
};

QByteArray floats(const std::vector<float> &values)
{
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    out.setFloatingPointPrecision(QDataStream::SinglePrecision);
    for (float value : values) {
        out << value;
    }
    return bytes;
}

QByteArray ints16(const std::vector<qint16> &values)
{
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    for (auto value : values) {
        out << value;
    }
    return bytes;
}

// An impulse of `size` samples at 48 kHz peaking at sample `peak`.
std::vector<float> impulse(int size, int peak)
{
    std::vector<float> values(static_cast<size_t>(size));
    for (int i = 0; i < size; ++i) {
        values[static_cast<size_t>(i)] = i == peak ? 0.9f : 0.01f * std::sin(0.3f * static_cast<float>(i));
    }
    return values;
}

// A snapshot with a frequency response (magnitude within ±20 dB, so OSM's
// import reads it in its relative scale) and, if `withImpulse`, an
// impulse response sampled at 48 kHz, peak at 0 ms.
std::shared_ptr<Stored> snapshot(bool withFrequency, bool withImpulse)
{
    auto stored = std::make_shared<Stored>();
    if (withFrequency) {
        std::vector<Abstract::Data::FTData> data;
        for (int i = 1; i <= 200; ++i) {
            const float frequency = 20.f * std::pow(1000.f, static_cast<float>(i) / 200.f);
            const float dB = 12.f * std::sin(static_cast<float>(i) * 0.07f) + 0.5f;
            Complex phase;
            phase.polar(2.9f * std::sin(static_cast<float>(i) * 0.05f));
            Abstract::Data::FTData row{};
            row.frequency = frequency;
            row.module = std::pow(10.f, (dB - 70.f) / 20.f);
            row.magnitude = std::pow(10.f, dB / 20.f);
            row.phase = phase;
            row.coherence = 0.5f + 0.5f * std::abs(std::cos(static_cast<float>(i) * 0.1f));
            data.push_back(row);
        }
        stored->setFrequencyDomainData(std::move(data));
    }
    if (withImpulse) {
        std::vector<Abstract::Data::TimeData> data;
        const auto values = impulse(480, 100);
        const float dt = 1000.f / 48000;
        for (int i = 0; i < 480; ++i) {
            data.push_back({static_cast<float>(i - 100) * dt, values[static_cast<size_t>(i)]});
        }
        stored->setTimeDomainData(std::move(data));
    }
    stored->setName("Snapshot");
    stored->setActive(true);
    return stored;
}

} // namespace

class TestImport : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void readersMatchImport();
    void transferReadAsOsm();
    void guess_data();
    void guess();
    void tooLarge();
    void wav_data();
    void wav();
    void wavValues();
    void importIsAnUndoStep();
    void unclearAsks();
    void refused_data();
    void refused();
    void impulseHeaderIsNotASample();
    void exportFormats();
    void roundTrip_data();
    void roundTrip();
    void wavRoundTrip();
    void textHeaderNamesTheApp();
    void commands();

private:
    QString path(const QString &name) const
    {
        return QDir(m_dir->path()).filePath(name);
    }
    QString write(const QString &name, const QByteArray &content) const
    {
        QFile file(path(name));
        if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size()) {
            return {};
        }
        return file.fileName();
    }
    ImportExportViewModel &io()
    {
        return *m_app->importExport();
    }
    TracesViewModel &traces()
    {
        return *m_app->traces();
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<AppViewModel> m_app;
};

void TestImport::initTestCase()
{
    QCoreApplication::setApplicationName("Test app");
}

void TestImport::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    AppViewModel::Options options;
    options.settingsPath = path("settings.ini");
    options.dataFolder = path("data");
    m_app = std::make_unique<AppViewModel>(options);
}

void TestImport::cleanup()
{
    m_app.reset();
    m_dir.reset();
}

// The readers are OSM's import code moved, not changed: what they return
// is what SourceList::import() adds, value for value.
void TestImport::readersMatchImport()
{
    const auto transfer = QUrl::fromLocalFile(write("t.txt", "Header\n20\t-3,5\t10\t0.9\n40\t*\t-20\n80\t1.25\t30\t0.5\n"));
    const auto impulseFile = QUrl::fromLocalFile(write("i.csv", "-0.5,0.1\n0,1\n0.5,-0.2\n"));
    Wav wav{3, 1, 48000, 32, -1, 16, {}};
    wav.samples = floats(impulse(64, 10));
    const auto wavFile = QUrl::fromLocalFile(write("w.wav", wav.bytes()));

    SourceList list;
    QVERIFY(list.import(transfer, SourceList::TRANSFER_TXT));
    QVERIFY(list.import(impulseFile, SourceList::IMPULSE_CSV));
    QVERIFY(list.import(wavFile, SourceList::IMPULSE_WAV));
    const std::shared_ptr<Stored> read[] = {SourceList::readTransfer(transfer, "\t"),
                                            SourceList::readImpulse(impulseFile, ","), SourceList::readWav(wavFile)};
    for (int n = 0; n < 3; ++n) {
        auto *added = dynamic_cast<Stored *>(list.get(n).get());
        QVERIFY(added && read[n]);
        QCOMPARE(read[n]->name(), added->name());
        QCOMPARE(read[n]->notes(), added->notes());
        QCOMPARE(read[n]->frequencyDomainSize(), added->frequencyDomainSize());
        for (unsigned int i = 0; i < added->frequencyDomainSize(); ++i) {
            QCOMPARE(read[n]->frequency(i), added->frequency(i));
            QCOMPARE(read[n]->module(i), added->module(i));
            QCOMPARE(read[n]->magnitudeRaw(i), added->magnitudeRaw(i));
            QCOMPARE(read[n]->phase(i).real, added->phase(i).real);
            QCOMPARE(read[n]->phase(i).imag, added->phase(i).imag);
            QCOMPARE(read[n]->coherence(i), added->coherence(i));
        }
        QCOMPARE(read[n]->timeDomainSize(), added->timeDomainSize());
        for (unsigned int i = 0; i < added->timeDomainSize(); ++i) {
            QCOMPARE(read[n]->impulseTime(i), added->impulseTime(i));
            QCOMPARE(read[n]->impulseValue(i), added->impulseValue(i));
        }
    }
    QTest::ignoreMessage(QtWarningMsg, "Couldn't open file");
    QVERIFY(!SourceList::readTransfer(QUrl::fromLocalFile(path("missing.txt")), "\t"));
}

// OSM's rules, computed the way its code computes them, so exactly: below
// 30 dB the levels are relative (module 70 dB under 140), above it they
// are absolute and the magnitude is relative to the largest; "*" reads 0,
// a decimal comma a point, phase in degrees, coherence 1 when missing.
void TestImport::transferReadAsOsm()
{
    struct Row {
        float frequency, dB, degrees, coherence;
    };
    for (const bool absolute : {false, true}) {
        const QList<Row> rows{{20, absolute ? 85.f : -3.5f, 10, 0.9f},
                              {40, 0, -20, 1},
                              {80, absolute ? 94.25f : 1.25f, 30, 0.5f}};
        const QByteArray content = absolute ? "20\t85\t10\t0.9\n40\t*\t-20\n80\t94,25\t30\t0.5\n"
                                            : "20\t-3.5\t10\t0.9\n40\t*\t-20\n80\t1,25\t30\t0.5\n";
        const auto read = SourceList::readTransfer(QUrl::fromLocalFile(write("osm.txt", content)), "\t");
        QVERIFY(read);
        QCOMPARE(read->frequencyDomainSize(), 3u);
        const float largest = absolute ? 94.25f : 0;
        for (unsigned int i = 0; i < 3; ++i) {
            const auto &row = rows[static_cast<int>(i)];
            Complex phase;
            phase.polar(M_PI * row.degrees / 180.f);
            QCOMPARE(read->frequency(i), row.frequency);
            QCOMPARE(read->Abstract::Data::module(i), std::pow(10.f, (row.dB + (absolute ? 0 : 70) - 140) / 20.f));
            QCOMPARE(read->Abstract::Data::magnitudeRaw(i), std::pow(10.f, (row.dB - largest) / 20.f));
            QCOMPARE(read->Abstract::Data::phase(i).real, phase.real);
            QCOMPARE(read->Abstract::Data::phase(i).imag, phase.imag);
            QCOMPARE(read->Abstract::Data::coherence(i), row.coherence);
        }
    }
}

void TestImport::guess_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QByteArray>("content");
    QTest::addColumn<Kind>("kind");
    QTest::addColumn<QString>("separator");
    QTest::addColumn<int>("columns");

    // Stored::saveTXT(), saveCSV() and saveCal()
    QTest::newRow("app txt") << "a.txt" << QByteArray("Created with Test app\n\n0\t*\t*\t1\n2.9\t-3.2\t12\t0.98\n5.8\t-3.1\t11\t0.97\n")
                             << Kind::Transfer << "\t" << 4;
    QTest::newRow("app csv") << "a.csv" << QByteArray("2.9,-3.2,12,0.98\n5.8,-3.1,11,0.97\n8.7,-3,10,0.9\n")
                             << Kind::Transfer << "," << 4;
    QTest::newRow("app cal") << "a.cal" << QByteArray("1.03\t-3.2\t12\t\n1.09\t-3.1\t11\t\n1.15\t-3\t10\t\n")
                             << Kind::Transfer << "\t" << 3;
    // Stored::saveFRD()
    QTest::newRow("app frd") << "a.frd" << QByteArray("2.9 -3.2 12 0.98\n5.8 -3.1 11 0.97\n8.7 -3 10 0.9\n")
                             << Kind::Transfer << " " << 4;
    // a mic calibration file: two columns, log-spaced, a quoted first line
    QTest::newRow("mic cal txt") << "mic.txt"
                                 << QByteArray("\"Sens Factor =-1.378dB, SERNO: 7000001\"\n10.054\t-0.3048\n"
                                               "10.179\t-0.2885\n20.1\t-0.1\n40.3\t0\n1000\t0\n")
                                 << Kind::Transfer << "\t" << 2;
    // space-separated, a header naming the columns
    QTest::newRow("spaces, header") << "rew.txt"
                                    << QByteArray("* Data exported\n* Freq(Hz) SPL(dB) Phase(degrees)\n20.000 75.1 -45\n"
                                                  "20.5 75.3 -44\n21.0 75.4 -43\n")
                                    << Kind::Transfer << " " << 3;
    // a semicolon and decimal commas, as spreadsheets write in much of Europe
    QTest::newRow("semicolons") << "eu.csv" << QByteArray("20,5;-3,25;45\n40;-3;44\n80;-2,5;43\n")
                                << Kind::Transfer << ";" << 3;
    QTest::newRow("impulse, negative time") << "ir.txt" << QByteArray("-1\t0.01\n-0.5\t0.02\n0\t1\n0.5\t-0.3\n")
                                            << Kind::Impulse << "\t" << 2;
    QTest::newRow("impulse, header") << "ir.csv" << QByteArray("Time (ms),Amplitude\n0,1\n0.5,-0.3\n1,0.1\n")
                                     << Kind::Impulse << "," << 2;
    QTest::newRow("bins, header") << "fft.txt" << QByteArray("Frequency\tdB\n0\t-50\n2.9\t-3\n5.8\t-2\n8.7\t-1\n")
                                  << Kind::Transfer << "\t" << 2;
    // evenly spaced from 0 and no header: FFT bins or a time axis
    QTest::newRow("unclear") << "x.txt" << QByteArray("0\t-50\n2.9\t-3\n5.8\t-2\n8.7\t-1\n")
                             << Kind::Unclear << "\t" << 2;
    QTest::newRow("wav") << "a.wav" << Wav{3, 1, 48000, 32, -1, 16, floats(impulse(8, 2))}.bytes() << Kind::Wav
                         << "" << 0;
}

void TestImport::guess()
{
    QFETCH(QString, name);
    QFETCH(QByteArray, content);
    QFETCH(Kind, kind);
    QFETCH(QString, separator);
    QFETCH(int, columns);
    const auto result = ImportFile::guess(write(name, content));
    QCOMPARE(result.problem, QString());
    QCOMPARE(result.kind, kind);
    QCOMPARE(result.separator, separator);
    QCOMPARE(result.columns, columns);
    if (kind != Kind::Wav) {
        QVERIFY(!result.preview.isEmpty());
        QVERIFY(result.preview.size() <= ImportFile::PREVIEW_ROWS);
    }
}

void TestImport::tooLarge()
{
    QFile file(path("large.txt"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.resize(ImportFile::MAX_BYTES + 1));
    file.close();
    QCOMPARE(ImportFile::guess(file.fileName()).problem, QString("larger than 64 MiB"));
}

// The WAV files the engine reads safely, and the ones it would not.
void TestImport::wav_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<QString>("problem");   // its start; empty: accepted

    const auto samples16 = ints16({0, 1000, 32767, -32767, 5, 0});
    const auto samples32f = floats(impulse(16, 4));
    QTest::newRow("float") << Wav{3, 1, 48000, 32, -1, 16, samples32f}.bytes() << "";
    QTest::newRow("pcm 16") << Wav{1, 1, 44100, 16, -1, 16, samples16}.bytes() << "";
    QTest::newRow("pcm 24") << Wav{1, 1, 48000, 24, -1, 16, QByteArray(30, '\1')}.bytes() << "";
    QTest::newRow("pcm 32") << Wav{1, 1, 96000, 32, -1, 16, QByteArray(40, '\1')}.bytes() << "";
    QTest::newRow("stereo") << Wav{3, 2, 48000, 32, -1, 16, samples32f}.bytes() << "";
    Wav chunk{3, 1, 48000, 32, -1, 16, samples32f};
    chunk.before = QByteArray("LIST\x04\0\0\0abcd", 12);
    QTest::newRow("a chunk before fmt") << chunk.bytes() << "";

    QTest::newRow("not riff") << QByteArray("RIFX\0\0\0\0WAVE", 12) << "not a RIFF WAVE file";
    QTest::newRow("empty") << QByteArray() << "not a RIFF WAVE file";
    Wav noFormat{3, 1, 48000, 32, -1, 16, samples32f};
    noFormat.noFormat = true;
    QTest::newRow("no fmt") << noFormat.bytes() << "the data chunk comes before";
    Wav dataFirst{3, 1, 48000, 32, -1, 16, samples32f};
    dataFirst.dataFirst = true;
    QTest::newRow("data first") << dataFirst.bytes() << "the data chunk comes before";
    QTest::newRow("fmt of 18 bytes") << Wav{1, 1, 48000, 16, -1, 18, samples16}.bytes() << "a format chunk of 18";
    QTest::newRow("extensible") << Wav{0xFFFE, 1, 48000, 24, -1, 16, QByteArray(30, '\1')}.bytes() << "format 65534";
    QTest::newRow("pcm 8") << Wav{1, 1, 48000, 8, -1, 16, QByteArray(8, '\1')}.bytes() << "format 1 with 8-bit";
    QTest::newRow("pcm 12") << Wav{1, 1, 48000, 12, 2, 16, samples16}.bytes() << "format 1 with 12-bit";
    QTest::newRow("float 64") << Wav{3, 1, 48000, 64, -1, 16, QByteArray(64, '\0')}.bytes() << "format 3 with 64-bit";
    QTest::newRow("block 0") << Wav{3, 1, 48000, 32, 0, 16, samples32f}.bytes() << "1 channels in blocks of 0";
    QTest::newRow("block 1") << Wav{1, 1, 48000, 16, 1, 16, samples16}.bytes() << "1 channels in blocks of 1";
    QTest::newRow("no channels") << Wav{3, 0, 48000, 32, 4, 16, samples32f}.bytes() << "0 channels";
    QTest::newRow("rate 0") << Wav{3, 1, 0, 32, -1, 16, samples32f}.bytes() << "a sample rate of 0 Hz";
    QTest::newRow("rate 1 MHz") << Wav{3, 1, 1000000, 32, -1, 16, samples32f}.bytes() << "a sample rate of 1000000";
    Wav truncated{3, 1, 48000, 32, -1, 16, samples32f};
    truncated.dataSize = 1 << 20;
    QTest::newRow("truncated") << truncated.bytes() << "1048576 bytes of data, 64 in the file";
    QTest::newRow("two frames") << Wav{3, 1, 48000, 32, -1, 16, floats({0.5f, 1})}.bytes() << "2 frames of data";
    QTest::newRow("no data") << Wav{3, 1, 48000, 32, -1, 16, {}}.bytes().chopped(8) << "no data chunk";
}

void TestImport::wav()
{
    QFETCH(QByteArray, bytes);
    QFETCH(QString, problem);
    const auto file = write("test.wav", bytes);
    const auto found = ImportFile::checkWav(file);
    QVERIFY2(problem.isEmpty() ? found.isEmpty() : found.startsWith(problem), qPrintable(found));

    // through File ▸ Import: refused before the engine reads it
    QSignalSpy message(&io(), &ImportExportViewModel::message);
    if (!problem.isEmpty()) {
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("import .*test.wav: "));
    }
    const int row = io().importFile(QUrl::fromLocalFile(file));
    QCOMPARE(row >= 0, problem.isEmpty());
    QCOMPARE(traces().rowCount(), problem.isEmpty() ? 1 : 0);
    if (!problem.isEmpty()) {
        QCOMPARE(message.count(), 1);
        QCOMPARE(message.at(0).at(0).toString(), QString("test.wav isn't a WAV file the app can read. It reads PCM of "
                                                         "16, 24 or 32 bits and 32-bit float."));
        QVERIFY(m_app->banners()->contains("import"));
    }
}

// What the engine makes of a WAV file (WavFile::nextSample(), importWav()):
// the first channel, PCM divided by the type's largest value, the time in
// ms from the largest sample. Computed as it computes them: exact.
void TestImport::wavValues()
{
    const std::vector<qint16> pcm{0, 1000, 32767, -32767, 5, 0};
    Wav wav{1, 1, 44100, 16, -1, 16, ints16(pcm)};
    const int row = io().importFile(QUrl::fromLocalFile(write("pcm.wav", wav.bytes())));
    QVERIFY(row >= 0);
    const auto *stored = dynamic_cast<Stored *>(traces().source(row).get());
    QVERIFY(stored);
    QCOMPARE(stored->timeDomainSize(), 6u);
    // the time adds dt per sample; the first largest |value| (32767 at
    // sample 2, before -32767) is 0 ms
    const float dt = 1000.f / 44100;
    std::vector<float> times{0};
    for (int i = 1; i < 6; ++i) {
        times.push_back(times.back() + dt);
    }
    for (unsigned int i = 0; i < 6; ++i) {
        QCOMPARE(stored->impulseValue(i), static_cast<float>(pcm[i]) / 32767);
        QCOMPARE(stored->impulseTime(i), times[i] - times[2]);
    }

    // stereo: the left channel
    const auto left = impulse(8, 3);
    std::vector<float> interleaved;
    for (float value : left) {
        interleaved.push_back(value);
        interleaved.push_back(-1);
    }
    Wav stereo{3, 2, 48000, 32, -1, 16, floats(interleaved)};
    const int stereoRow = io().importFile(QUrl::fromLocalFile(write("stereo.wav", stereo.bytes())));
    const auto *stereoStored = dynamic_cast<Stored *>(traces().source(stereoRow).get());
    QVERIFY(stereoStored);
    QCOMPARE(stereoStored->timeDomainSize(), 8u);
    for (unsigned int i = 0; i < 8; ++i) {
        QCOMPARE(stereoStored->impulseValue(i), left[i]);
    }
}

void TestImport::importIsAnUndoStep()
{
    const auto file = QUrl::fromLocalFile(write("Speaker.txt", "20\t-3\t10\n40\t-2\t5\n80\t0\t0\n"));
    const int row = io().importFile(file);
    QVERIFY(row >= 0);
    QCOMPARE(traces().kind(row), TracesViewModel::Snapshot);
    QCOMPARE(traces().currentIndex(), row);
    QCOMPARE(traces().source(row)->name(), QString("Speaker.txt"));
    QCOMPARE(m_app->undo()->undoText(), QString("Undo Add 'Speaker.txt'"));
    m_app->undo()->undo();
    QCOMPARE(traces().rowCount(), 0);
    m_app->undo()->redo();
    QCOMPARE(traces().rowCount(), 1);

    // D70: each import its own colour slot, the lowest no trace uses
    auto slot = [this](int row) {
        return traces().data(traces().index(row), TracesViewModel::SlotRole).toInt();
    };
    const int second = io().importFile(QUrl::fromLocalFile(write("Sub.txt", "20\t-3\t10\n40\t-2\t5\n80\t0\t0\n")));
    QVERIFY(second >= 0);
    QCOMPARE(slot(row), 0);
    QCOMPARE(slot(second), 1);
    QVERIFY(traces().source(row)->color() != traces().source(second)->color());
}

void TestImport::unclearAsks()
{
    const auto file = QUrl::fromLocalFile(write("x.txt", "0\t-50\n2.9\t-3\n5.8\t-2\n8.7\t-1\n"));
    QSignalSpy ask(&io(), &ImportExportViewModel::askColumns);
    QCOMPARE(io().importFile(file), -1);
    QCOMPARE(traces().rowCount(), 0);
    QCOMPARE(ask.count(), 1);
    QCOMPARE(ask.at(0).at(0).toUrl(), file);
    const auto preview = ask.at(0).at(1).toList();
    QCOMPARE(preview.size(), 4);
    QCOMPARE(preview.at(1).toStringList(), (QStringList{"2.9", "-3"}));
    QCOMPARE(ask.at(0).at(2).toInt(), 2);

    const int asImpulse = io().importAs(file, ImportExportViewModel::Impulse);
    QVERIFY(asImpulse >= 0);
    QCOMPARE(traces().source(asImpulse)->timeDomainSize(), 4u);
    QCOMPARE(traces().source(asImpulse)->frequencyDomainSize(), 0u);
    const int asTransfer = io().importAs(file, ImportExportViewModel::Transfer);
    QVERIFY(asTransfer >= 0);
    QCOMPARE(traces().source(asTransfer)->frequencyDomainSize(), 4u);
}

void TestImport::refused_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QByteArray>("content");
    QTest::addColumn<QString>("logged");

    QTest::newRow("empty") << "a.txt" << QByteArray() << "no line holds two numbers";
    QTest::newRow("words") << "a.csv" << QByteArray("Frequency,Level\nlow,high\n") << "no line holds two numbers";
    QTest::newRow("binary") << "a.txt" << QByteArray("\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16) << "no line holds two numbers";
    QTest::newRow("nan level") << "a.txt" << QByteArray("20\t-3\n40\tnan\n80\t0\n") << "row 1 (40 Hz)";
    QTest::newRow("inf frequency") << "a.txt" << QByteArray("20\t-3\ninf\t-2\n80\t0\n") << "a frequency of inf Hz";
    QTest::newRow("negative frequency") << "a.cal" << QByteArray("-20\t-3\n40\t-2\n80\t0\n") << "a frequency of -20 Hz";
    // a level the engine's module overflows on: 10^((1e30 - 140) / 20)
    QTest::newRow("huge level") << "a.txt" << QByteArray("20\t-3\n40\t1e30\n80\t0\n") << "row 1 (40 Hz)";
    QTest::newRow("nan phase") << "a.txt" << QByteArray("20\t-3\tnan\n40\t-2\t0\n80\t0\t0\n") << "row 0 (20 Hz)";
    QTest::newRow("impulse nan") << "a.txt" << QByteArray("-1\t0.1\n0\tnan\n1\t0\n") << "sample 1 isn't a number";
    QTest::newRow("impulse of two") << "a.txt" << QByteArray("-1\t0.1\n0\t1\n") << "2 samples, fewer than three";
}

// Data the engine reads but the plots can't show is refused, with one
// message and the reason in the log.
void TestImport::refused()
{
    QFETCH(QString, name);
    QFETCH(QByteArray, content);
    QFETCH(QString, logged);
    const auto file = write(name, content);
    QSignalSpy message(&io(), &ImportExportViewModel::message);
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("import .*" + QRegularExpression::escape(name) + ": "
                                                          + QRegularExpression::escape(logged)));
    QCOMPARE(io().importFile(QUrl::fromLocalFile(file)), -1);
    QCOMPARE(traces().rowCount(), 0);
    QCOMPARE(message.count(), 1);
    QCOMPARE(message.at(0).at(0).toString(),
             name + " isn't a transfer function or impulse response file, or it is damaged.");
    QVERIFY(!m_app->undo()->canUndo());
}

// The impulse import skips a line whose first two fields are not numbers,
// such as a header, as the transfer-function import does. OSM's kept every
// line of two fields, so a header became a first sample of 0 at 0 ms (U22,
// fixed by fix 22). Exact comparisons: each value is one decimal number
// read as a float, as the file has it.
void TestImport::impulseHeaderIsNotASample()
{
    const auto file = QUrl::fromLocalFile(write("ir.csv", "Time (ms),Amplitude\n-1,0.1\n-0.5,0.2\n0,1\n0.5,-0.3\n"));
    const int row = io().importFile(file);
    QVERIFY(row >= 0);
    const auto source = traces().source(row);
    QCOMPARE(source->timeDomainSize(), 4u);
    const float times[] = {-1.f, -0.5f, 0.f, 0.5f};
    const float values[] = {0.1f, 0.2f, 1.f, -0.3f};
    for (unsigned int i = 0; i < 4; ++i) {
        QCOMPARE(source->impulseTime(i), times[i]);
        QCOMPARE(source->impulseValue(i), values[i]);
    }
}

void TestImport::exportFormats()
{
    auto suffixes = [this](int row) {
        QStringList list;
        for (const auto &format : io().exportFormats(row)) {
            list << format.toMap().value("suffix").toString();
        }
        return list;
    };
    const int both = traces().addImported(Shared::Source{snapshot(true, true)});
    const int frequency = traces().addImported(Shared::Source{snapshot(true, false)});
    const int time = traces().addImported(Shared::Source{snapshot(false, true)});
    QCOMPARE(suffixes(both), (QStringList{"osm", "cal", "txt", "csv", "frd", "wav"}));
    QCOMPARE(suffixes(frequency), (QStringList{"osm", "cal", "txt", "csv", "frd"}));
    QCOMPARE(suffixes(time), (QStringList{"osm", "wav"}));
    QCOMPARE(io().exportFormats(-1), QVariantList{});

    // two samples at the same time: Stored::saveWAV() would divide by zero
    auto same = snapshot(false, false);
    same->setTimeDomainData({{0, 0.1f}, {1, 0.5f}, {1, 0.2f}});
    const int sameRow = traces().addImported(Shared::Source{same});
    QCOMPARE(suffixes(sameRow), QStringList{"osm"});
    QCOMPARE(ImportExportViewModel::wavRate(*same), 0);
    QCOMPARE(ImportExportViewModel::wavRate(*snapshot(false, true)), 48000);

    // a suffix that isn't one of its formats is added; a typed one wins
    QVERIFY(io().exportSnapshot(time, QUrl::fromLocalFile(path("ir")), "wav"));
    QVERIFY(QFile::exists(path("ir.wav")));
    QVERIFY(io().exportSnapshot(both, QUrl::fromLocalFile(path("typed.csv")), "txt"));
    QVERIFY(QFile::exists(path("typed.csv")));
    QVERIFY(!QFile::exists(path("typed.csv.txt")));
    QVERIFY(!io().exportSnapshot(time, QUrl::fromLocalFile(path("no")), "txt"));
}

void TestImport::roundTrip_data()
{
    QTest::addColumn<QString>("suffix");
    QTest::newRow("txt") << "txt";
    QTest::newRow("csv") << "csv";
    QTest::newRow("frd") << "frd";
}

// What Export ▸ Snapshot writes, File ▸ Import reads back. QTextStream
// writes 6 significant digits, so each value comes back within half a unit
// of the sixth, at most 5e-6 of itself, and parsing it into a float rounds
// by at most FLT_EPSILON / 2 more. Then each path's own float roundings, of
// at most one ulp (FLT_EPSILON relative) each:
// * magnitude (dB): 10^(m/20) and back, 20 log10(): the power's rounding is
//   20 / ln 10 = 8.69 times FLT_EPSILON in dB, the division by 20, the
//   logarithm and the product by 20 add at most 2 FLT_EPSILON of |m|;
// * phase: to degrees and back (two roundings each way, of the angle),
//   sin and cos, then atan2: four FLT_EPSILON of (|φ| + 1) rad covers them.
// Within ±20 dB the import keeps OSM's relative scale (D70), so the values
// written are the values read.
void TestImport::roundTrip()
{
    QFETCH(QString, suffix);
    const auto original = snapshot(true, false);
    const int row = traces().addImported(Shared::Source{original});
    const auto file = path("round." + suffix);
    QVERIFY(io().exportSnapshot(row, QUrl::fromLocalFile(file), suffix));
    const int back = io().importFile(QUrl::fromLocalFile(file));
    QVERIFY(back >= 0);
    const auto source = traces().source(back);
    QCOMPARE(source->frequencyDomainSize(), original->frequencyDomainSize());
    constexpr float text = 5e-6f;
    for (unsigned int i = 0; i < original->frequencyDomainSize(); ++i) {
        const float f = original->frequency(i), m = original->magnitude(i), c = original->coherence(i);
        const float phase = original->phase(i).arg();
        QVERIFY2(std::abs(source->frequency(i) - f) <= (text + FLT_EPSILON) * f,
                 qPrintable(QString("%1: %2 Hz, %3 Hz").arg(i).arg(source->frequency(i)).arg(f)));
        QVERIFY2(std::abs(source->magnitude(i) - m) <= text * std::abs(m) + FLT_EPSILON * (8.7f + 2 * std::abs(m)),
                 qPrintable(QString("%1: %2 dB, %3 dB").arg(i).arg(source->magnitude(i)).arg(m)));
        const float difference = std::remainder(source->phase(i).arg() - phase, 2 * static_cast<float>(M_PI));
        QVERIFY2(std::abs(difference) <= text * std::abs(phase) + 4 * FLT_EPSILON * (std::abs(phase) + 1),
                 qPrintable(QString("%1: %2 rad off").arg(i).arg(difference)));
        QVERIFY2(std::abs(source->coherence(i) - c) <= (text + FLT_EPSILON) * c,
                 qPrintable(QString("%1: %2, %3").arg(i).arg(source->coherence(i)).arg(c)));
    }
}

// WAV: 32-bit float out and in, so the values are exact. The import gives
// each sample's time as a running float sum of dt, minus the peak's: each
// of the 480 additions rounds by at most half an ulp of the sum, under
// 10 ms here (ulp 2^-20 ms), so the times are within 480.5 of those
// half-ulps (2.3e-4 ms, 1.1 % of a sample) of the snapshot's i × dt.
void TestImport::wavRoundTrip()
{
    const auto original = snapshot(false, true);
    const int row = traces().addImported(Shared::Source{original});
    QVERIFY(io().exportSnapshot(row, QUrl::fromLocalFile(path("round.wav")), "wav"));
    const int back = io().importFile(QUrl::fromLocalFile(path("round.wav")));
    QVERIFY(back >= 0);
    const auto source = traces().source(back);
    QCOMPARE(source->timeDomainSize(), original->timeDomainSize());
    const float halfUlp = (std::nextafter(10.f, 16.f) - 10.f) / 2;
    const float bound = (static_cast<float>(original->timeDomainSize()) + 0.5f) * halfUlp;
    for (unsigned int i = 0; i < original->timeDomainSize(); ++i) {
        QCOMPARE(source->impulseValue(i), original->impulseValue(i));
        QVERIFY2(std::abs(source->impulseTime(i) - original->impulseTime(i)) <= bound,
                 qPrintable(QString("%1: %2 ms, %3 ms").arg(i).arg(source->impulseTime(i)).arg(original->impulseTime(i))));
    }
}

// CLAUDE.md rule 7: a text export names the app, not OSM.
void TestImport::textHeaderNamesTheApp()
{
    const int row = traces().addImported(Shared::Source{snapshot(true, true)});
    for (const QString suffix : {"txt", "csv", "frd", "cal", "osm"}) {
        QVERIFY(io().exportSnapshot(row, QUrl::fromLocalFile(path("brand." + suffix)), suffix));
        QFile file(path("brand." + suffix));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto content = file.readAll();
        QVERIFY2(!content.contains("Open Sound Meter"), qPrintable(suffix));
        if (suffix == "txt") {
            QVERIFY(content.startsWith("Created with Test app\n\n"));
        }
    }
}

// §15's commands: Import and Export ▸ Plot image always, Export ▸ Snapshot
// with a snapshot current.
void TestImport::commands()
{
    auto &commands = *m_app->commands();
    QVERIFY(commands.isEnabled("file.import"));
    QVERIFY(commands.isEnabled("file.exportImage"));
    QVERIFY(!commands.isEnabled("file.exportSnapshot"));
    QCOMPARE(commands.reason("file.exportSnapshot"), QString("Select a snapshot first."));
    traces().addImported(Shared::Source{snapshot(true, false)});
    commands.refresh();
    QVERIFY(commands.isEnabled("file.exportSnapshot"));

    QSignalSpy ui(m_app.get(), &AppViewModel::uiAction);
    for (const auto *id : {"file.import", "file.exportSnapshot", "file.exportImage"}) {
        QVERIFY(commands.trigger(id));
        QCOMPARE(ui.takeFirst().at(0).toString(), QString(id));
    }
}

QTEST_MAIN(TestImport)
#include "tst_import.moc"
