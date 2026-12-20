// SPDX-License-Identifier: GPL-3.0-or-later
//
// Offline runner: feeds recorded two-channel signals through a real
// Measurement, the way an audio device would, and writes what the measurement
// produces. The same file builds against the Qt 5 sources of branch tests-ci
// (qt5/offline-runner.pro) and against the Qt 6 engine (CMake target
// offline-runner), so the two builds can be compared value for value. See
// docs/PLAN.md §1.2 and tools/offline-runner/README.md.
//
// How a case runs, without changing any engine file:
//
//  1. The fake audio::Client (fakeclient.cpp) reports one input device with the
//     signal's sample rate and two channels; openInput() returns a Stream that
//     never delivers audio.
//  2. Measurement's constructor starts its own timer thread, which calls
//     transform() every 80 ms. The runner connects to readyRead with a direct
//     connection: the first transform() that completes on the timer thread
//     (with no audio yet, so on zeros) parks that thread inside the handler
//     until the case is over. From then on only the runner calls transform().
//  3. The queued onSampleRateChanged() is delivered, then called once more
//     explicitly, so the state does not depend on whether it ran before or
//     after that first transform().
//  4. The case's settings are applied through the public setters.
//  5. Each tick writes round(sampleRate * 0.080) frames of interleaved float32
//     with writeData() and calls transform(), as the timer would.
//  6. At the listed ticks the outputs are captured: every frequency-domain and
//     time-domain array, levels and the delay estimate.
//
// Every case runs twice in fresh Measurement objects; the runner fails if the
// two runs differ in any bit.

#include <QCoreApplication>
#include <QCommandLineParser>
#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QMetaEnum>
#include <QSemaphore>
#include <QThread>
#include <QUrl>

#include <atomic>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <new>
#include <utility>
#include <vector>

#include "source/measurement.h"
#include "audio/client.h"
#include "generator/generatorthread.h"
// For the .osm fixtures (--fixtures): every item type a session can hold.
#include "sourcelist.h"
#include "source/equalizer.h"
#include "source/filtersource.h"
#include "source/group.h"
#include "source/sourcewindowing.h"
#include "source/standardline.h"
#include "source/stored.h"
#include "source/union.h"

#include "fakeclient.h"
#include "wavreader.h"

namespace {

const int kRunnerFormatVersion = 1;
const int kDecimatedPoints = 16;

struct Settings {
    Meta::Measurement::Mode mode = Meta::Measurement::FFT14;
    WindowFunction::Type window = WindowFunction::Type::Hann;
    Meta::Measurement::AverageType averageType = Meta::Measurement::LPF;
    Filter::Frequency filtersFrequency = Filter::Frequency::FourthHz;
    unsigned int average = 1;
    int delay = 0;
    bool polarity = false;
    float gainDb = 0.f;
    float offsetDb = 0.f;
    Meta::Measurement::InputFilter inputFilter = Meta::Measurement::InputFilter::Z;
    unsigned int dataChanel = 0;
    unsigned int referenceChanel = 1;
    QString calibration;
    bool loop = false;
};

struct Case {
    QString name;
    QString signal;
    int ticks = 0;
    QList<int> captures;
    Settings settings;
};

struct Array {
    QString name;
    bool frequencyDomain = false;
    std::vector<float> values;
};

struct Capture {
    int tick = 0;
    unsigned int frequencyDomainSize = 0;
    unsigned int timeDomainSize = 0;
    long estimated = 0;
    long estimatedDelta = 0;
    std::vector<Array> arrays;
};

template <typename E> bool parseEnum(const QJsonValue &value, E &out, QString &error)
{
    if (value.isUndefined()) {
        return true;
    }
    const QMetaEnum meta = QMetaEnum::fromType<E>();
    bool ok = false;
    const int v = meta.keyToValue(value.toString().toLatin1().constData(), &ok);
    if (!ok) {
        error = QStringLiteral("unknown %1 value '%2'").arg(QString::fromLatin1(meta.name()), value.toString());
        return false;
    }
    out = static_cast<E>(v);
    return true;
}

bool parseCase(const QJsonObject &o, Case &c, QString &error)
{
    c.name = o.value(QStringLiteral("name")).toString();
    c.signal = o.value(QStringLiteral("signal")).toString();
    c.ticks = o.value(QStringLiteral("ticks")).toInt();
    for (const auto &v : o.value(QStringLiteral("captures")).toArray()) {
        c.captures << v.toInt();
    }
    if (c.name.isEmpty() || c.signal.isEmpty() || c.ticks <= 0 || c.captures.isEmpty()) {
        error = QStringLiteral("case needs name, signal, ticks and captures");
        return false;
    }
    for (int t : std::as_const(c.captures)) {
        if (t < 1 || t > c.ticks) {
            error = QStringLiteral("%1: capture tick %2 out of range").arg(c.name).arg(t);
            return false;
        }
    }

    const QJsonObject s = o.value(QStringLiteral("settings")).toObject();
    Settings &st = c.settings;
    if (!parseEnum(s.value(QStringLiteral("mode")), st.mode, error)
            || !parseEnum(s.value(QStringLiteral("window")), st.window, error)
            || !parseEnum(s.value(QStringLiteral("averageType")), st.averageType, error)
            || !parseEnum(s.value(QStringLiteral("filtersFrequency")), st.filtersFrequency, error)
            || !parseEnum(s.value(QStringLiteral("inputFilter")), st.inputFilter, error)) {
        error = c.name + QStringLiteral(": ") + error;
        return false;
    }
    st.average = static_cast<unsigned int>(s.value(QStringLiteral("average")).toInt(static_cast<int>(st.average)));
    st.delay = s.value(QStringLiteral("delay")).toInt(st.delay);
    st.polarity = s.value(QStringLiteral("polarity")).toBool(st.polarity);
    st.gainDb = static_cast<float>(s.value(QStringLiteral("gainDb")).toDouble(st.gainDb));
    st.offsetDb = static_cast<float>(s.value(QStringLiteral("offsetDb")).toDouble(st.offsetDb));
    st.dataChanel = static_cast<unsigned int>(s.value(QStringLiteral("dataChanel")).toInt(
                                                  static_cast<int>(st.dataChanel)));
    st.referenceChanel = static_cast<unsigned int>(s.value(QStringLiteral("referenceChanel")).toInt(
                                                       static_cast<int>(st.referenceChanel)));
    st.calibration = s.value(QStringLiteral("calibration")).toString();
    st.loop = s.value(QStringLiteral("loop")).toBool(false);
    return true;
}

//! Parks the timer thread of one Measurement (see step 2 above).
class TimerGate
{
public:
    explicit TimerGate(Qt::HANDLE runnerThread) : m_runnerThread(runnerThread) {}

    void onReadyRead()
    {
        if (QThread::currentThreadId() == m_runnerThread || m_engaged.exchange(true)) {
            return;
        }
        m_parked.release();
        m_open.acquire();
    }
    bool waitParked(int ms)
    {
        return m_parked.tryAcquire(1, ms);
    }
    void open()
    {
        m_open.release();
    }

private:
    Qt::HANDLE m_runnerThread;
    std::atomic<bool> m_engaged {false};
    QSemaphore m_parked, m_open;
};

//! Measurement allocated over zeroed memory, so that a member the constructor
//! leaves uninitialised starts as zero in every run and build. OSM 1.5.2 left
//! m_resetDelay so (U12 initialises it to false, the value zeroing gave);
//! the zeroing stays for the Qt 5 build of tests-ci, which still has it.
struct MeasurementDeleter {
    void operator()(Measurement *m) const
    {
        m->~Measurement();
        ::operator delete(static_cast<void *>(m));
    }
};
using MeasurementPtr = std::unique_ptr<Measurement, MeasurementDeleter>;

MeasurementPtr makeMeasurement(audio::Client &client, GeneratorThread &generator)
{
    void *memory = ::operator new(sizeof(Measurement));
    std::memset(memory, 0, sizeof(Measurement));
#ifdef OFFLINE_RUNNER_SINGLETONS
    // The Qt 5 reference build of tests-ci: Measurement finds the client
    // and the generator through their singletons.
    Q_UNUSED(client)
    Q_UNUSED(generator)
    return MeasurementPtr(new (memory) Measurement(nullptr));
#else
    return MeasurementPtr(new (memory) Measurement(client, generator, nullptr));
#endif
}

void applySettings(Measurement &m, const Settings &s, const QString &signalDir)
{
    m.setMode(s.mode);
    m.setWindowFunctionType(s.window);
    m.setAverageType(s.averageType);
    m.setFiltersFrequency(s.filtersFrequency);
    m.setAverage(s.average);
    m.setDelay(s.delay);
    m.setPolarity(s.polarity);
    m.setGain(s.gainDb);
    m.setOffset(s.offsetDb);
    m.setInputFilter(s.inputFilter);
    m.setDataChanel(s.dataChanel);
    m.setReferenceChanel(s.referenceChanel);
    if (!s.calibration.isEmpty()) {
        const QString path = QDir(signalDir).filePath(s.calibration);
        if (!m.loadCalibrationFile(QUrl::fromLocalFile(path))) {
            qFatal("cannot load calibration file %s", qPrintable(path));
        }
        m.setCalibration(true);
    }
}

Capture capture(const Measurement &m, int tick)
{
    Capture c;
    c.tick = tick;
    c.frequencyDomainSize = m.frequencyDomainSize();
    c.timeDomainSize = m.timeDomainSize();
    c.estimated = m.estimated();
    c.estimatedDelta = m.estimatedDelta();

    const unsigned int n = c.frequencyDomainSize;
    auto fd = [&](const char *name, auto get) {
        Array a{QString::fromLatin1(name), true, {}};
        a.values.reserve(n);
        for (unsigned int i = 0; i < n; ++i) {
            a.values.push_back(get(i));
        }
        c.arrays.push_back(std::move(a));
    };
    fd("frequency",    [&](unsigned int i) { return m.frequency(i); });
    fd("module",       [&](unsigned int i) { return m.module(i); });
    fd("magnitude",    [&](unsigned int i) { return m.magnitude(i); });
    fd("magnitudeRaw", [&](unsigned int i) { return m.magnitudeRaw(i); });
    fd("phaseRe",      [&](unsigned int i) { return m.phase(i).real; });
    fd("phaseIm",      [&](unsigned int i) { return m.phase(i).imag; });
    fd("coherence",    [&](unsigned int i) { return m.coherence(i); });
    fd("peakSquared",  [&](unsigned int i) { return m.peakSquared(i); });
    fd("crestFactor",  [&](unsigned int i) { return m.crestFactor(i); });

    const unsigned int t = c.timeDomainSize;
    auto td = [&](const char *name, auto get) {
        Array a{QString::fromLatin1(name), false, {}};
        a.values.reserve(t);
        for (unsigned int i = 0; i < t; ++i) {
            a.values.push_back(get(i));
        }
        c.arrays.push_back(std::move(a));
    };
    td("impulseTime",  [&](unsigned int i) { return m.impulseTime(i); });
    td("impulseValue", [&](unsigned int i) { return m.impulseValue(i); });

    // Levels: level then peak for each weighting curve, Fast then Slow; then
    // the reference level and the two peak readouts.
    Array levels{QStringLiteral("levels"), false, {}};
    const Weighting::Curve curves[] = {Weighting::A, Weighting::B, Weighting::C, Weighting::K, Weighting::Z};
    const Meter::Time times[] = {Meter::Fast, Meter::Slow};
    for (auto curve : curves) {
        for (auto time : times) {
            levels.values.push_back(m.level(curve, time));
            levels.values.push_back(m.peak(curve, time));
        }
    }
    levels.values.push_back(m.referenceLevel());
    levels.values.push_back(m.measurementPeak());
    levels.values.push_back(m.referencePeak());
    c.arrays.push_back(std::move(levels));
    return c;
}

QByteArray bytesOf(const std::vector<float> &v)
{
    return QByteArray(reinterpret_cast<const char *>(v.data()), static_cast<int>(v.size() * sizeof(float)));
}

QByteArray sha256(const std::vector<float> &v)
{
    return QCryptographicHash::hash(bytesOf(v), QCryptographicHash::Sha256).toHex();
}

QJsonValue jsonFloat(float f)
{
    if (std::isnan(f)) {
        return QStringLiteral("nan");
    }
    if (std::isinf(f)) {
        return f > 0 ? QStringLiteral("inf") : QStringLiteral("-inf");
    }
    return static_cast<double>(f);
}

//! Indices for the decimated copy: log-spaced over frequency-domain arrays
//! (bins crowd at high frequency), linear over the others.
std::vector<size_t> decimationIndices(size_t n, bool logSpaced)
{
    std::vector<size_t> idx;
    if (n == 0) {
        return idx;
    }
    if (n <= static_cast<size_t>(kDecimatedPoints)) {
        for (size_t i = 0; i < n; ++i) idx.push_back(i);
        return idx;
    }
    for (int k = 0; k < kDecimatedPoints; ++k) {
        const double f = static_cast<double>(k) / (kDecimatedPoints - 1);
        size_t i = logSpaced
                   ? static_cast<size_t>(std::lround(std::pow(static_cast<double>(n - 1), f)))
                   : static_cast<size_t>(std::lround(f * static_cast<double>(n - 1)));
        if (logSpaced && k == 0) {
            i = 0;
        }
        if (idx.empty() || i > idx.back()) {
            idx.push_back(i);
        }
    }
    return idx;
}

struct RunResult {
    std::vector<Capture> captures;
    double seconds = 0;
};

//! Called after each capture, with the Measurement as it is at that tick.
using CaptureHook = std::function<void(Measurement &, int tick)>;

bool runCase(audio::Client &client, GeneratorThread &generator, const Case &c, const offline::Wav &wav,
             const QString &signalDir, RunResult &result, QString &error, const CaptureHook &onCapture = {})
{
    const unsigned int frames = static_cast<unsigned int>(std::lround(wav.sampleRate * 0.080));
    const size_t needed = static_cast<size_t>(c.ticks + (c.settings.loop ? 1 : 0)) * frames;
    if (wav.channelCount != 2 || wav.frames() < needed) {
        error = QStringLiteral("%1: signal %2 needs 2 channels and %3 frames").arg(c.name, c.signal).arg(needed);
        return false;
    }

    offline::setInputFormat(wav.sampleRate, wav.channelCount);
    TimerGate gate(QThread::currentThreadId());
    MeasurementPtr m = makeMeasurement(client, generator);
    QObject::connect(m.get(), &Abstract::Source::readyRead, m.get(), [&gate]() {
        gate.onReadyRead();
    }, Qt::DirectConnection);

    QCoreApplication::sendPostedEvents();
    if (!gate.waitParked(10000)) {
        error = QStringLiteral("%1: the measurement timer did not run").arg(c.name);
        gate.open();
        return false;
    }
    QCoreApplication::sendPostedEvents();
    if (m->sampleRate() != wav.sampleRate) {
        error = QStringLiteral("%1: measurement runs at %2 Hz, signal is %3 Hz").arg(c.name).arg(m->sampleRate()).arg(
                    wav.sampleRate);
        gate.open();
        return false;
    }
    m->onSampleRateChanged();
    applySettings(*m, c.settings, signalDir);
    QCoreApplication::sendPostedEvents();

    const float *data = wav.samples.data();
    const qint64 blockBytes = static_cast<qint64>(frames) * wav.channelCount * static_cast<qint64>(sizeof(float));
    auto feedLoop = [&](int block) {
        // The loop reference is the recording's reference channel, delivered
        // the way GeneratorThread::sampleOut delivers generated samples.
        const float *p = data + static_cast<size_t>(block) * frames * wav.channelCount;
        for (unsigned int i = 0; i < frames; ++i) {
            m->newSampleFromGenerator(p[i * wav.channelCount + 1]);
        }
    };

    QElapsedTimer timer;
    timer.start();
    if (c.settings.loop) {
        feedLoop(0);
    }
    for (int tick = 1; tick <= c.ticks; ++tick) {
        if (c.settings.loop) {
            // writeData() takes loop samples only when twice the block is
            // buffered (Stream depth 2), so stay one block ahead.
            feedLoop(tick);
        }
        m->writeData(reinterpret_cast<const char *>(data + static_cast<size_t>(tick - 1) * frames * wav.channelCount),
                     blockBytes);
        m->transform();
        if (c.captures.contains(tick)) {
            result.captures.push_back(capture(*m, tick));
            if (onCapture) {
                onCapture(*m, tick);
            }
        }
    }
    result.seconds = timer.elapsed() / 1000.0;

    gate.open();
    m.reset();
    return true;
}

QJsonObject describeCase(const Case &c, const RunResult &run, bool repeatable, const QString &dumpPath)
{
    QJsonArray captures;
    QFile dump(dumpPath);
    const bool dumping = !dumpPath.isEmpty() && dump.open(QIODevice::WriteOnly);
    qint64 offset = 0;
    for (const auto &cap : run.captures) {
        QJsonObject arrays;
        for (const auto &a : cap.arrays) {
            QJsonArray indices, values;
            for (size_t i : decimationIndices(a.values.size(), a.frequencyDomain)) {
                indices.append(static_cast<qint64>(i));
                values.append(jsonFloat(a.values[i]));
            }
            QJsonObject ao{
                {QStringLiteral("n"), static_cast<qint64>(a.values.size())},
                {QStringLiteral("sha256"), QString::fromLatin1(sha256(a.values))},
                {QStringLiteral("indices"), indices},
                {QStringLiteral("values"), values},
            };
            if (dumping) {
                ao.insert(QStringLiteral("offset"), offset);
                const QByteArray bytes = bytesOf(a.values);
                dump.write(bytes);
                offset += bytes.size();
            }
            arrays.insert(a.name, ao);
        }
        captures.append(QJsonObject{
            {QStringLiteral("tick"), cap.tick},
            {QStringLiteral("frequencyDomainSize"), static_cast<qint64>(cap.frequencyDomainSize)},
            {QStringLiteral("timeDomainSize"), static_cast<qint64>(cap.timeDomainSize)},
            {QStringLiteral("estimated"), static_cast<qint64>(cap.estimated)},
            {QStringLiteral("estimatedDelta"), static_cast<qint64>(cap.estimatedDelta)},
            {QStringLiteral("arrays"), arrays},
        });
    }
    return QJsonObject{
        {QStringLiteral("name"), c.name},
        {QStringLiteral("signal"), c.signal},
        {QStringLiteral("repeatable"), repeatable},
        {QStringLiteral("captures"), captures},
    };
}

bool sameBits(const RunResult &a, const RunResult &b)
{
    if (a.captures.size() != b.captures.size()) {
        return false;
    }
    for (size_t i = 0; i < a.captures.size(); ++i) {
        const auto &x = a.captures[i], &y = b.captures[i];
        if (x.estimated != y.estimated || x.estimatedDelta != y.estimatedDelta || x.arrays.size() != y.arrays.size()) {
            return false;
        }
        for (size_t j = 0; j < x.arrays.size(); ++j) {
            const auto &u = x.arrays[j].values, &v = y.arrays[j].values;
            if (u.size() != v.size() || std::memcmp(u.data(), v.data(), u.size() * sizeof(float)) != 0) {
                return false;
            }
        }
    }
    return true;
}

// --- .osm fixtures (docs/PLAN.md §1.2 step 5) --------------------------------
//
// What the engine this runner is built against writes to .osm files, for the
// loader tests of Phase 4 (ARCHITECTURE.md §6). Built from tests-ci, these are
// files as OSM 1.5.2 saves them. Only Stored items carry data arrays; they
// come from real measurements run as above, so the data is reproducible. All
// other items save their settings only; the settings below differ from the
// defaults where that is cheap, so a loader that ignores a key is caught.

//! A list as the engine constructs one for a session: no Measurement is added
//! on construction, and Measurements read from a file get this client and
//! generator.
std::unique_ptr<SourceList> makeList(audio::Client &client, GeneratorThread &generator)
{
#ifdef OFFLINE_RUNNER_SINGLETONS
    Q_UNUSED(client)
    Q_UNUSED(generator)
    return std::make_unique<SourceList>(nullptr, false);
#else
    auto list = std::make_unique<SourceList>();
    list->setMeasurementFactory([&client, &generator]() {
        return std::make_shared<Measurement>(client, generator);
    });
    return list;
#endif
}

template <typename T> std::shared_ptr<T> as(const Shared::Source &source)
{
    auto typed = std::dynamic_pointer_cast<T>(static_cast<const std::shared_ptr<Abstract::Source> &>(source));
    if (!typed) {
        qFatal("unexpected item type %s", source ? qPrintable(source->objectName()) : "(null)");
    }
    return typed;
}

//! Distance between two float32 values in units in the last place.
qint64 ulpDistance(double a, double b)
{
    auto ordered = [](double v) {
        const float f = static_cast<float>(v);
        qint32 bits;
        std::memcpy(&bits, &f, sizeof bits);
        return bits < 0 ? static_cast<qint64>(std::numeric_limits<qint32>::min()) - bits : static_cast<qint64>(bits);
    };
    return std::abs(ordered(a) - ordered(b));
}

//! What a round trip changed. Structural changes (a key or array element
//! added or lost, a type changed) are always wrong. Changed values are
//! recorded by path, and summarised grouped by path with the array indices
//! replaced by [*], except a last one (the column of a data row).
struct Differences {
    struct Group {
        int count = 0;
        double maxAbs = 0;
        qint64 maxUlps = 0;
        QString example;
    };
    QStringList structural;
    QJsonObject changed;            // path -> value after the round trip
    QMap<QString, Group> groups;

    void compare(const QJsonValue &a, const QJsonValue &b, const QString &path)
    {
        if (a.type() != b.type()) {
            structural << path + QStringLiteral(": types differ");
        } else if (a.isObject()) {
            const QJsonObject x = a.toObject(), y = b.toObject();
            for (auto it = x.begin(); it != x.end(); ++it) {
                if (y.contains(it.key())) {
                    compare(it.value(), y.value(it.key()), path + QLatin1Char('.') + it.key());
                } else {
                    structural << path + QLatin1Char('.') + it.key() + QStringLiteral(": lost");
                }
            }
            for (auto it = y.begin(); it != y.end(); ++it) {
                if (!x.contains(it.key())) {
                    structural << path + QLatin1Char('.') + it.key() + QStringLiteral(": added");
                }
            }
        } else if (a.isArray()) {
            const QJsonArray x = a.toArray(), y = b.toArray();
            if (x.size() != y.size()) {
                structural << path + QStringLiteral(": %1 elements, then %2").arg(x.size()).arg(y.size());
                return;
            }
            for (int i = 0; i < x.size(); ++i) {
                compare(x.at(i), y.at(i), path + QStringLiteral("[%1]").arg(i));
            }
        } else if (a != b) {
            changed[path] = b;
            static const QRegularExpression index(QStringLiteral("\\[\\d+\\](?=.)"));
            QString pattern = path;
            pattern.replace(index, QStringLiteral("[*]"));
            Group &g = groups[pattern];
            if (g.count++ == 0) {
                g.example = path;
            }
            if (a.isDouble()) {
                g.maxAbs = std::max(g.maxAbs, std::abs(a.toDouble() - b.toDouble()));
                g.maxUlps = std::max(g.maxUlps, ulpDistance(a.toDouble(), b.toDouble()));
            }
        }
    }

    QString describe() const
    {
        QStringList lines;
        for (auto it = groups.begin(); it != groups.end(); ++it) {
            const Group &g = it.value();
            lines << QStringLiteral("  %1: %2 value(s), largest |difference| %3 (%4 float ulp), e.g. %5")
                  .arg(it.key()).arg(g.count).arg(g.maxAbs, 0, 'g', 3).arg(g.maxUlps).arg(g.example);
        }
        return lines.join(QLatin1Char('\n'));
    }
};

//! Opens an .osm file with SourceList::load() and serialises what was loaded
//! the way the file was written, then compares the two.
bool roundTrip(audio::Client &client, GeneratorThread &generator, const QString &path, Differences &out,
               QString &error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("cannot open %1").arg(path);
        return false;
    }
    const QJsonObject expected = QJsonDocument::fromJson(file.readAll()).object();
    auto list = makeList(client, generator);
    if (!list->load(QUrl::fromLocalFile(path))) {
        error = QStringLiteral("%1: SourceList::load() failed").arg(path);
        return false;
    }
    QJsonObject got{{QStringLiteral("type"), expected.value(QStringLiteral("type"))}};
    if (expected.value(QStringLiteral("type")).toString() == QLatin1String("sourcelsist")) {
        got[QStringLiteral("list")] = list->toJSON();
        got[QStringLiteral("selected")] = list->selectedIndex();
    } else if (list->count() == 1) {
        got[QStringLiteral("data")] = list->toJSON().at(0).toObject().value(QStringLiteral("data"));
    }
    list->clean();
    out.compare(expected, got, QString());
    return true;
}

//! The round trip of each fixture must change exactly what it changed in the
//! build that wrote the fixtures (roundtrip.json), to the same bits, and
//! nothing else. OSM 1.5.2 does not round-trip every value: a snapshot keeps
//! its phase as a complex number, saves its angle and, when loading, rebuilds
//! a unit vector from it, so arg(polar(x)) can differ from x in the last bit.
bool checkFixtures(audio::Client &client, GeneratorThread &generator, const QString &dir,
                   const QStringList &files, QString &error)
{
    QFile recorded(QDir(dir).filePath(QStringLiteral("roundtrip.json")));
    if (!recorded.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("cannot open %1").arg(recorded.fileName());
        return false;
    }
    const QJsonObject expected = QJsonDocument::fromJson(recorded.readAll()).object()
                                 .value(QStringLiteral("changed")).toObject();
    bool ok = true;
    for (const QString &name : files) {
        Differences d;
        if (!roundTrip(client, generator, QDir(dir).filePath(name), d, error)) {
            return false;
        }
        const QJsonObject want = expected.value(name).toObject();
        if (!d.structural.isEmpty()) {
            qCritical("%s: the round trip changes its structure:\n  %s", qPrintable(name),
                      qPrintable(d.structural.mid(0, 10).join(QStringLiteral("\n  "))));
            ok = false;
        } else if (d.changed != want) {
            qCritical("%s: the round trip changes %d value(s), the recorded one %d:\n%s", qPrintable(name),
                      static_cast<int>(d.changed.size()), static_cast<int>(want.size()), qPrintable(d.describe()));
            ok = false;
        } else if (d.changed.isEmpty()) {
            qInfo("%-14s opens and saves again unchanged", qPrintable(name));
        } else {
            qInfo("%-14s opens and saves again with the recorded %d change(s), bit for bit:\n%s",
                  qPrintable(name), static_cast<int>(d.changed.size()), qPrintable(d.describe()));
        }
    }
    if (!ok) {
        error = QStringLiteral("the fixtures do not round-trip as recorded");
    }
    return ok;
}

//! Records what the round trip of each fixture changes, for checkFixtures().
bool recordRoundTrip(audio::Client &client, GeneratorThread &generator, const QString &dir,
                     const QStringList &files, QString &error)
{
    QJsonObject changed;
    for (const QString &name : files) {
        Differences d;
        if (!roundTrip(client, generator, QDir(dir).filePath(name), d, error)) {
            return false;
        }
        if (!d.structural.isEmpty()) {
            error = QStringLiteral("%1: the round trip changes its structure: %2").arg(name, d.structural.first());
            return false;
        }
        changed[name] = d.changed;
    }
    QFile out(QDir(dir).filePath(QStringLiteral("roundtrip.json")));
    if (!out.open(QIODevice::WriteOnly)) {
        error = QStringLiteral("cannot write %1").arg(out.fileName());
        return false;
    }
    const QJsonObject root{
        {QStringLiteral("about"), QStringLiteral("Values that change when the engine that wrote these files opens "
                                                 "and saves them again (tools/offline-runner/main.cpp, "
                                                 "checkFixtures).")},
        {QStringLiteral("writtenBy"), QStringLiteral("Qt %1").arg(QString::fromLatin1(qVersion()))},
        {QStringLiteral("changed"), changed},
    };
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

const QStringList kFixtureFiles {
    QStringLiteral("session.osm"), QStringLiteral("stored.osm"), QStringLiteral("equalizer.osm")};

bool writeFixtures(audio::Client &client, GeneratorThread &generator, const QString &signalDir,
                   const QString &dir, QString &error)
{
    offline::Wav wav;
    if (!offline::readWav(QDir(signalDir).filePath(QStringLiteral("pink_room_48k.wav")), wav, error)) {
        return false;
    }

    // A measurement with settings away from the defaults, a calibration file
    // included. FFT 2^12 keeps the snapshots small (2048 bins, 4096 samples).
    Case settings;
    settings.name = QStringLiteral("fixture.fft12");
    settings.signal = QStringLiteral("pink_room_48k.wav");
    settings.ticks = 30;
    settings.captures = {12, 30};
    settings.settings.mode = Meta::Measurement::FFT12;
    settings.settings.window = WindowFunction::Type::Hamming;
    settings.settings.filtersFrequency = Filter::Frequency::HalfHz;
    settings.settings.delay = 144;
    settings.settings.polarity = true;
    settings.settings.gainDb = 3.f;
    settings.settings.offsetDb = -1.5f;
    settings.settings.inputFilter = Meta::Measurement::InputFilter::A;
    settings.settings.calibration = QStringLiteral("mic_calibration.txt");

    // A log-frequency measurement: its snapshot has no uniform frequency grid.
    Case lft;
    lft.name = QStringLiteral("fixture.lft");
    lft.signal = settings.signal;
    lft.ticks = 30;
    lft.captures = {30};
    lft.settings.mode = Meta::Measurement::LFT;

    Shared::Source measurement;
    QVector<Shared::Source> snapshots;
    RunResult unused;
    if (!runCase(client, generator, settings, wav, signalDir, unused, error, [&](Measurement &m, int tick) {
        snapshots.append(m.store());
        if (tick == settings.captures.last()) {
            measurement = m.clone();
        }
    })) {
        return false;
    }
    if (!runCase(client, generator, lft, wav, signalDir, unused, error, [&](Measurement &m, int) {
        snapshots.append(m.store());
    })) {
        return false;
    }
    if (!measurement || snapshots.size() != 3) {
        error = QStringLiteral("fixtures: the measurements gave no snapshots");
        return false;
    }
    // Measurement::clone() (the app's "duplicate") leaves out the offset and
    // the input filter; set them so the file carries them.
    auto settingsOnly = as<Measurement>(measurement);
    settingsOnly->setName(QStringLiteral("Fixture measurement"));
    settingsOnly->setOffset(settings.settings.offsetDb);
    settingsOnly->setInputFilter(settings.settings.inputFilter);
    // SourceList::storeItem() makes a new snapshot active; so do we.
    for (const auto &snapshot : snapshots) {
        snapshot->setActive(true);
    }
    const Shared::Source early = snapshots.at(0), late = snapshots.at(1), logFrequency = snapshots.at(2);

    // The session, in the order the app would build it: sources first, then
    // the items that refer to them by UUID.
    auto list = makeList(client, generator);
    list->appendItem(measurement, true);
    list->appendItem(early, true);
    list->appendItem(late, true);
    list->appendItem(logFrequency, true);

    auto difference = as<Union>(list->addUnion());
    difference->setSource(0, late);
    difference->setSource(1, early);
    difference->setOperation(Union::Diff);
    difference->setType(Union::dB);
    difference->setActive(true);

    auto filter = as<FilterSource>(list->addFilter());
    filter->setType(FilterSource::LinkwitzRileyHPF);
    filter->setOrder(4);
    filter->setCornerFrequency(80.f);
    filter->setPolarity(true);

    auto windowing = as<Windowing>(list->addWindowing());
    windowing->setSource(late);
    windowing->setMode(Windowing::FFT12);
    windowing->setWindowFunctionType(WindowFunction::Type::BlackmanHarris);
    windowing->setWide(20.f);
    windowing->setActive(true);

    auto line = as<StandardLine>(list->addStandardLine());
    line->setMode(StandardLine::WEIGHTING_A);
    line->setLoudness(70.f);

    auto group = as<Source::Group>(list->addGroup());
    group->setName(QStringLiteral("Fixture group"));
    list->moveToGroup(logFrequency->uuid(), group->uuid());
    group->sourceList()->addStandardLine();

    auto equalizer = as<Source::Equalizer>(list->addEqualizer());
    auto peak = as<FilterSource>(equalizer->sourceList()->addFilter());
    peak->setType(FilterSource::Peak);
    peak->setCornerFrequency(250.f);
    peak->setGain(-4.5f);
    peak->setQ(2.f);
    auto shelf = as<FilterSource>(equalizer->sourceList()->addFilter());
    shelf->setType(FilterSource::HighShelf);
    shelf->setCornerFrequency(8000.f);
    shelf->setGain(2.f);

    QDir().mkpath(dir);
    const QDir out(dir);
    bool ok = list->save(QUrl::fromLocalFile(out.filePath(kFixtureFiles.at(0))))
              && as<Stored>(logFrequency)->save(QUrl::fromLocalFile(out.filePath(kFixtureFiles.at(1))))
              && equalizer->save(QUrl::fromLocalFile(out.filePath(kFixtureFiles.at(2))));
    list->clean();
    if (!ok) {
        error = QStringLiteral("fixtures: cannot write to %1").arg(dir);
    }
    return ok;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("offline-runner"));
    // The engine prints debug lines (e.g. while loading a calibration file).
    QLoggingCategory::setFilterRules(QStringLiteral("default.debug=false"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Feeds recorded signals through a Measurement."));
    parser.addHelpOption();
    parser.addOption({QStringLiteral("cases"), QStringLiteral("Case list (JSON)."), QStringLiteral("file")});
    parser.addOption({QStringLiteral("signals"), QStringLiteral("Directory with the signals."), QStringLiteral("dir")});
    parser.addOption({QStringLiteral("out"), QStringLiteral("Output file (JSON)."), QStringLiteral("file")});
    parser.addOption({QStringLiteral("dump"), QStringLiteral("Also write every array to <dir>/<case>.f32."),
                      QStringLiteral("dir")});
    parser.addOption({QStringLiteral("only"), QStringLiteral("Run only cases whose name contains <text>."),
                      QStringLiteral("text")});
    parser.addOption({QStringLiteral("fixtures"),
                      QStringLiteral("Instead of the cases: write the .osm fixtures to <dir>, then check them."),
                      QStringLiteral("dir")});
    parser.addOption({QStringLiteral("check-fixtures"),
                      QStringLiteral("Instead of the cases: open the .osm fixtures in <dir> and save them again; "
                                     "nothing may change."),
                      QStringLiteral("dir")});
    parser.process(app);
    const QString fixturesOut = parser.value(QStringLiteral("fixtures"));
    const QString fixturesIn = fixturesOut.isEmpty() ? parser.value(QStringLiteral("check-fixtures")) : fixturesOut;
    if (fixturesIn.isEmpty() && (!parser.isSet(QStringLiteral("cases")) || !parser.isSet(QStringLiteral("signals"))
                                 || !parser.isSet(QStringLiteral("out")))) {
        parser.showHelp(2);
    }
    if (!fixturesOut.isEmpty() && !parser.isSet(QStringLiteral("signals"))) {
        parser.showHelp(2);
    }

    const QString signalDir = parser.value(QStringLiteral("signals"));
    const QString dumpDir = parser.value(QStringLiteral("dump"));
    const QString only = parser.value(QStringLiteral("only"));
    if (!dumpDir.isEmpty()) {
        QDir().mkpath(dumpDir);
    }

    // The app creates the audio client and the generator before any
    // measurement; Measurement's constructor connects to the generator. It
    // stays disabled. The client is the fake (fakeclient.cpp).
#ifdef OFFLINE_RUNNER_SINGLETONS
    audio::Client &client = *audio::Client::getInstance();
    auto *generator = new GeneratorThread(nullptr);
#else
    audio::Client client;
    auto *generator = new GeneratorThread(client, nullptr);
#endif
    auto stopGenerator = [generator]() {
        generator->quit();
        generator->wait(5000);
        delete generator;
    };

    if (!fixturesIn.isEmpty()) {
        QString error;
        const bool ok = (fixturesOut.isEmpty()
                         || (writeFixtures(client, *generator, signalDir, fixturesOut, error)
                             && recordRoundTrip(client, *generator, fixturesOut, kFixtureFiles, error)))
                        && checkFixtures(client, *generator, fixturesIn, kFixtureFiles, error);
        if (!ok) {
            qCritical("%s", qPrintable(error));
        }
        stopGenerator();
        return ok ? 0 : 1;
    }

    QFile casesFile(parser.value(QStringLiteral("cases")));
    if (!casesFile.open(QIODevice::ReadOnly)) {
        qCritical("cannot open %s", qPrintable(casesFile.fileName()));
        stopGenerator();
        return 2;
    }
    const QJsonObject root = QJsonDocument::fromJson(casesFile.readAll()).object();

    QJsonArray results;
    bool ok = true;
    QString error;
    QMap<QString, offline::Wav> signalCache;
    for (const auto &v : root.value(QStringLiteral("cases")).toArray()) {
        Case c;
        if (!parseCase(v.toObject(), c, error)) {
            qCritical("%s", qPrintable(error));
            ok = false;
            break;
        }
        if (!only.isEmpty() && !c.name.contains(only)) {
            continue;
        }
        if (!signalCache.contains(c.signal)) {
            offline::Wav wav;
            if (!offline::readWav(QDir(signalDir).filePath(c.signal), wav, error)) {
                qCritical("%s", qPrintable(error));
                ok = false;
                break;
            }
            signalCache.insert(c.signal, wav);
        }
        const offline::Wav &wav = signalCache[c.signal];

        RunResult first, second;
        if (!runCase(client, *generator, c, wav, signalDir, first, error)
                || !runCase(client, *generator, c, wav, signalDir, second, error)) {
            qCritical("%s", qPrintable(error));
            ok = false;
            break;
        }
        const bool repeatable = sameBits(first, second);
        if (!repeatable) {
            qCritical("%s: the two runs differ", qPrintable(c.name));
            ok = false;
        }
        const QString dumpPath = dumpDir.isEmpty() ? QString() : QDir(dumpDir).filePath(c.name + QStringLiteral(".f32"));
        results.append(describeCase(c, first, repeatable, dumpPath));
        qInfo("%-34s %s  %.2f s", qPrintable(c.name), repeatable ? "repeatable" : "NOT REPEATABLE", first.seconds);
    }

    stopGenerator();

    QJsonObject out{
        {QStringLiteral("format"), kRunnerFormatVersion},
        {QStringLiteral("qt"), QString::fromLatin1(qVersion())},
#if defined(__clang__)
        {QStringLiteral("compiler"), QStringLiteral("clang " __clang_version__)},
#elif defined(__GNUC__)
        {QStringLiteral("compiler"), QStringLiteral("gcc " __VERSION__)},
#elif defined(_MSC_VER)
        {QStringLiteral("compiler"), QStringLiteral("msvc %1").arg(_MSC_FULL_VER)},
#endif
        {QStringLiteral("arch"), QSysInfo::buildCpuArchitecture()},
        {QStringLiteral("cases"), results},
    };
    QFile outFile(parser.value(QStringLiteral("out")));
    if (!outFile.open(QIODevice::WriteOnly)) {
        qCritical("cannot write %s", qPrintable(outFile.fileName()));
        return 2;
    }
    outFile.write(QJsonDocument(out).toJson(QJsonDocument::Indented));
    return ok ? 0 : 1;
}
