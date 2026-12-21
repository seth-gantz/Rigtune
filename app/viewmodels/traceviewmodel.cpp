// SPDX-License-Identifier: GPL-3.0-or-later
#include "traceviewmodel.h"

#include <cmath>

#include <QDateTime>
#include <QLocale>

#include "appearanceviewmodel.h"
#include "devicelistviewmodel.h"
#include "format.h"
#include "source/measurement.h"
#include "source/stored.h"
#include "source/union.h"
#include "tracesviewmodel.h"

namespace {

constexpr unsigned int FALLBACK_RATE = 48000;   // before a measurement has run on any device

// §5.4: Fast, Balanced, Detailed
constexpr Meta::Measurement::Mode RESOLUTION_MODES[] = {
    Meta::Measurement::FFT13, Meta::Measurement::FFT14, Meta::Measurement::FFT15};

} // namespace

// --- TraceViewModel

TraceViewModel::TraceViewModel(TracesViewModel &traces, AppearanceViewModel &appearance,
                               DeviceListViewModel &devices, QObject *parent)
    : QObject(parent),
      m_traces(traces),
      m_measurement(new MeasurementSettingsViewModel(traces, appearance, devices, this)),
      m_snapshot(new SnapshotViewModel(traces, appearance, this))
{
}

bool TraceViewModel::valid() const
{
    return static_cast<bool>(m_source);
}

int TraceViewModel::row() const
{
    return m_row;
}

QString TraceViewModel::name() const
{
    return m_source ? m_source->name() : QString{};
}

void TraceViewModel::setName(const QString &name)
{
    m_traces.rename(m_row, name);
}

QColor TraceViewModel::color() const
{
    return m_source ? m_source->color() : QColor{};
}

int TraceViewModel::kind() const
{
    return m_traces.kind(m_row);
}

QString TraceViewModel::kindLabel() const
{
    return m_traces.kindLabel(m_row);
}

bool TraceViewModel::editable() const
{
    return m_source && m_traces.kind(m_row) != TracesViewModel::Other;
}

QStringList TraceViewModel::inputs() const
{
    QStringList names;
    if (auto *computed = qobject_cast<Union *>(m_source.get())) {
        for (const auto &input : computed->sources()) {
            if (input) {
                names.append(input->name());
            }
        }
    }
    return names;
}

MeasurementSettingsViewModel *TraceViewModel::measurement() const
{
    return m_measurement;
}

SnapshotViewModel *TraceViewModel::snapshot() const
{
    return m_snapshot;
}

void TraceViewModel::setTrace(int row)
{
    const auto source = m_traces.source(row);
    if (source == m_source) {
        // the same trace, perhaps on another row, or with new app state
        m_row = source ? row : -1;
        m_measurement->setMeasurement(m_row, m_traces.measurement(m_row));
        m_snapshot->setSnapshot(m_row, qobject_cast<Stored *>(source.get()));
        emit traceChanged();
        return;
    }
    for (const auto &connection : std::as_const(m_connections)) {
        disconnect(connection);
    }
    m_connections.clear();
    m_source = source;
    m_row = source ? row : -1;
    if (source) {
        m_connections << connect(source.get(), &Abstract::Source::nameChanged, this, &TraceViewModel::nameChanged);
        m_connections << connect(source.get(), &Abstract::Source::colorChanged, this, &TraceViewModel::colorChanged);
    }
    m_measurement->setMeasurement(m_row, m_traces.measurement(m_row));
    m_snapshot->setSnapshot(m_row, qobject_cast<Stored *>(source.get()));
    emit traceChanged();
    emit nameChanged();
    emit colorChanged();
}

// --- MeasurementSettingsViewModel

MeasurementSettingsViewModel::MeasurementSettingsViewModel(TracesViewModel &traces, AppearanceViewModel &appearance,
                                                           DeviceListViewModel &devices, QObject *parent)
    : QObject(parent), m_traces(traces), m_appearance(appearance), m_devices(devices)
{
    connect(&m_traces, &TracesViewModel::delayNotFound, this, [this](const QUuid &uuid, const QString &text) {
        if (m_measurement && m_measurement->uuid() == uuid) {
            setFindDelayMessage(text);
        }
    });
    connect(&m_traces, &TracesViewModel::delayFound, this, [this](const QUuid &uuid) {
        if (m_measurement && m_measurement->uuid() == uuid) {
            setFindDelayMessage({});
        }
    });
    connect(&m_devices, &DeviceListViewModel::devicesChanged, this, &MeasurementSettingsViewModel::changed);
    connect(&m_appearance, &AppearanceViewModel::metricUnitsChanged, this, &MeasurementSettingsViewModel::changed);
}

void MeasurementSettingsViewModel::setMeasurement(int row, Measurement *measurement)
{
    m_row = row;
    if (measurement == m_measurement) {
        emit changed();
        return;
    }
    for (const auto &connection : std::as_const(m_connections)) {
        disconnect(connection);
    }
    m_connections.clear();
    m_measurement = measurement;
    setFindDelayMessage({});
    if (measurement) {
        auto settingChanged = [this]() {
            emit changed();
        };
        m_connections << connect(measurement, &Measurement::deviceIdChanged, this, settingChanged)
                      << connect(measurement, &Measurement::dataChanelChanged, this, settingChanged)
                      << connect(measurement, &Measurement::referenceChanelChanged, this, settingChanged)
                      << connect(measurement, &Measurement::modeChanged, this, settingChanged)
                      << connect(measurement, &Measurement::averageTypeChanged, this, settingChanged)
                      << connect(measurement, &Measurement::averageChanged, this, settingChanged)
                      << connect(measurement, &Measurement::filtersFrequencyChanged, this, settingChanged)
                      << connect(measurement, &Measurement::windowFunctionTypeChanged, this, settingChanged)
                      << connect(measurement, &Measurement::delayChanged, this, settingChanged)
                      << connect(measurement, &Measurement::polarityChanged, this, settingChanged)
                      << connect(measurement, &Measurement::gainChanged, this, settingChanged)
                      << connect(measurement, &Measurement::offsetChanged, this, settingChanged)
                      << connect(measurement, &Measurement::inputFilterChanged, this, settingChanged)
                      << connect(measurement, &Measurement::sampleRateChanged, this, settingChanged)
                      << connect(measurement, &Measurement::calibrationChanged, this, settingChanged)
                      << connect(measurement, &Measurement::calibrationLoadedChanged, this, settingChanged)
                      << connect(measurement, &Measurement::levelChanged, this,
                                 &MeasurementSettingsViewModel::levelsChanged)
                      << connect(measurement, &Measurement::referenceLevelChanged, this,
                                 &MeasurementSettingsViewModel::levelsChanged);
    }
    emit changed();
    emit levelsChanged();
}

bool MeasurementSettingsViewModel::valid() const
{
    return !m_measurement.isNull();
}

QString MeasurementSettingsViewModel::deviceId() const
{
    return m_measurement ? m_measurement->deviceId() : QString{};
}

void MeasurementSettingsViewModel::setDeviceId(const QString &id)
{
    if (!m_measurement || id == m_measurement->deviceId()) {
        return;
    }
    // Keep "internal reference" internal on a device with another count.
    const bool internal = !m_traces.isRtaOnly(m_row) && static_cast<int>(m_measurement->referenceChanel()) >= inputCount();
    edit(tr("Change interface"), {}, [&]() {
        m_measurement->setDeviceId(id);
        if (internal) {
            m_measurement->setReferenceChanel(static_cast<unsigned int>(inputCount()));
        }
    });
    emit m_traces.edited();
}

QStringList MeasurementSettingsViewModel::inputNames() const
{
    return m_measurement ? m_devices.inputChannels(m_measurement->deviceId()) : QStringList{};
}

int MeasurementSettingsViewModel::micChannel() const
{
    return m_measurement ? static_cast<int>(m_measurement->dataChanel()) : -1;
}

void MeasurementSettingsViewModel::setMicChannel(int channel)
{
    if (!m_measurement || channel < 0 || channel == micChannel()) {
        return;
    }
    edit(tr("Change mic input"), {}, [&]() {
        m_measurement->setDataChanel(static_cast<unsigned int>(channel));
    });
    emit m_traces.edited();
}

QStringList MeasurementSettingsViewModel::referenceOptions() const
{
    return inputNames() << tr("No loopback cable (internal reference)") << tr("None (RTA only)");
}

int MeasurementSettingsViewModel::referenceIndex() const
{
    if (!m_measurement) {
        return -1;
    }
    const int inputs = inputCount();
    if (m_traces.isRtaOnly(m_row)) {
        return inputs + 1;
    }
    return std::min(static_cast<int>(m_measurement->referenceChanel()), inputs);
}

void MeasurementSettingsViewModel::setReferenceIndex(int index)
{
    if (!m_measurement || index < 0 || index == referenceIndex()) {
        return;
    }
    const int inputs = inputCount();
    edit(tr("Change reference"), {}, [&]() {
        if (index > inputs) {
            m_traces.setRtaOnly(m_row, true);
        } else {
            m_measurement->setReferenceChanel(static_cast<unsigned int>(index));
            m_traces.setRtaOnly(m_row, false);
        }
    });
    emit changed();
    emit m_traces.edited();
}

int MeasurementSettingsViewModel::resolution() const
{
    return m_measurement ? resolutionOf(m_measurement->mode()) : Balanced;
}

void MeasurementSettingsViewModel::setResolution(int resolution)
{
    if (resolution < Fast || resolution > Detailed) {
        return;
    }
    setFftSizeIndex(RESOLUTION_MODES[resolution]);
}

QString MeasurementSettingsViewModel::resolutionText() const
{
    return m_measurement ? resolutionText(m_measurement->mode(), effectiveSampleRate()) : QString{};
}

QString MeasurementSettingsViewModel::customResolutionText() const
{
    if (!m_measurement) {
        return {};
    }
    const unsigned int size = fftSize(m_measurement->mode());
    return size ? tr("Custom: %1-point FFT").arg(size) : tr("Custom: log time window");
}

QStringList MeasurementSettingsViewModel::fftSizeNames() const
{
    QStringList names;
    for (int mode = Meta::Measurement::FFT10; mode <= Meta::Measurement::FFT16; ++mode) {
        names << QString::number(fftSize(mode));
    }
    return names << tr("Log time window");
}

int MeasurementSettingsViewModel::fftSizeIndex() const
{
    return m_measurement ? static_cast<int>(m_measurement->mode()) : -1;
}

void MeasurementSettingsViewModel::setFftSizeIndex(int index)
{
    if (!m_measurement || index < Meta::Measurement::FFT10 || index > Meta::Measurement::LFT || index == fftSizeIndex()) {
        return;
    }
    edit(tr("Change resolution"), {}, [&]() {
        m_measurement->setMode(static_cast<Meta::Measurement::Mode>(index));
    });
    emit m_traces.edited();
}

int MeasurementSettingsViewModel::averaging() const
{
    return m_measurement ? averagingOf(*m_measurement) : Long;
}

void MeasurementSettingsViewModel::setAveraging(int averaging)
{
    if (!m_measurement || averaging < AveragingOff || averaging > Long || averaging == this->averaging()) {
        return;
    }
    // D8: Basic choices are OSM's own modes.
    edit(tr("Change averaging"), {}, [&]() {
        if (averaging == AveragingOff) {
            m_measurement->setAverageType(Meta::Measurement::Off);
        } else {
            m_measurement->setAverageType(Meta::Measurement::LPF);
            m_measurement->setFiltersFrequency(averaging == Short    ? Filter::Frequency::OneHz
                                               : averaging == Medium ? Filter::Frequency::HalfHz
                                                                     : Filter::Frequency::FourthHz);
        }
    });
    emit m_traces.edited();
}

QStringList MeasurementSettingsViewModel::averagingNames() const
{
    return {tr("Off"), tr("Short"), tr("Medium"), tr("Long")};
}

QString MeasurementSettingsViewModel::averagingTip() const
{
    return tr("Longer averaging gives a steadier trace but reacts more slowly to changes. After a change, "
              "Short settles in about %1 s, Medium in %2 s and Long in %3 s.")
        .arg(SETTLE_SECONDS[Short])
        .arg(SETTLE_SECONDS[Medium])
        .arg(SETTLE_SECONDS[Long]);
}

int MeasurementSettingsViewModel::averagingType() const
{
    return m_measurement ? static_cast<int>(m_measurement->averageType()) : -1;
}

void MeasurementSettingsViewModel::setAveragingType(int type)
{
    if (!m_measurement || type < Meta::Measurement::Off || type > Meta::Measurement::FIFO || type == averagingType()) {
        return;
    }
    edit(tr("Change averaging type"), {}, [&]() {
        m_measurement->setAverageType(static_cast<Meta::Measurement::AverageType>(type));
    });
    emit m_traces.edited();
}

QStringList MeasurementSettingsViewModel::averagingTypeNames() const
{
    return {tr("Off"), tr("Low-pass"), tr("Average of last N")};
}

int MeasurementSettingsViewModel::lowPassIndex() const
{
    return m_measurement ? static_cast<int>(m_measurement->filtersFrequency()) : -1;
}

void MeasurementSettingsViewModel::setLowPassIndex(int index)
{
    if (!m_measurement || index < 0 || index > static_cast<int>(Filter::Frequency::OneHz) || index == lowPassIndex()) {
        return;
    }
    edit(tr("Change averaging"), {}, [&]() {
        m_measurement->setFiltersFrequency(static_cast<Filter::Frequency>(index));
    });
    emit m_traces.edited();
}

QStringList MeasurementSettingsViewModel::lowPassNames() const
{
    // Filter::Frequency's order
    return {tr("0.25 Hz"), tr("0.5 Hz"), tr("1 Hz")};
}

int MeasurementSettingsViewModel::fifoDepth() const
{
    return m_measurement ? static_cast<int>(m_measurement->average()) : 0;
}

void MeasurementSettingsViewModel::setFifoDepth(int depth)
{
    // OSM offered 1 to 100.
    if (!m_measurement || depth < 1 || depth > 100 || depth == fifoDepth()) {
        return;
    }
    edit(tr("Change averaging"), QStringLiteral("fifoDepth"), [&]() {
        m_measurement->setAverage(static_cast<unsigned int>(depth));
    });
    emit m_traces.edited();
}

int MeasurementSettingsViewModel::window() const
{
    return m_measurement ? static_cast<int>(m_measurement->windowFunctionType()) : -1;
}

void MeasurementSettingsViewModel::setWindow(int window)
{
    if (!m_measurement || window < WindowFunction::Rectangular || window > WindowFunction::Exponental
            || window == this->window()) {
        return;
    }
    edit(tr("Change window"), {}, [&]() {
        m_measurement->setWindowFunctionType(static_cast<WindowFunction::Type>(window));
    });
    emit m_traces.edited();
}

QStringList MeasurementSettingsViewModel::windowNames() const
{
    QStringList names;
    for (int window = WindowFunction::Rectangular; window <= WindowFunction::Exponental; ++window) {
        names << windowName(window);
    }
    return names;
}

int MeasurementSettingsViewModel::delaySamples() const
{
    return m_measurement ? m_measurement->delay() : 0;
}

void MeasurementSettingsViewModel::setDelaySamples(int samples)
{
    if (!m_measurement || samples == delaySamples()) {
        return;
    }
    edit(tr("Change delay"), QStringLiteral("delay"), [&]() {
        m_measurement->setDelay(samples);
    });
    emit m_traces.edited();
}

double MeasurementSettingsViewModel::delayMs() const
{
    return 1000.0 * delaySamples() / effectiveSampleRate();
}

QString MeasurementSettingsViewModel::delayText() const
{
    return m_appearance.delayText(delayMs());
}

bool MeasurementSettingsViewModel::polarity() const
{
    return m_measurement && m_measurement->polarity();
}

void MeasurementSettingsViewModel::setPolarity(bool invert)
{
    if (!m_measurement || invert == polarity()) {
        return;
    }
    edit(tr("Change polarity"), {}, [&]() {
        m_measurement->setPolarity(invert);
    });
    emit m_traces.edited();
}

double MeasurementSettingsViewModel::gain() const
{
    return m_measurement ? static_cast<double>(m_measurement->gain()) : 0.0;
}

void MeasurementSettingsViewModel::setGain(double dB)
{
    if (!m_measurement || static_cast<float>(dB) == m_measurement->gain()) {
        return;
    }
    edit(tr("Change gain"), QStringLiteral("gain"), [&]() {
        m_measurement->setGain(static_cast<float>(dB));
    });
    emit m_traces.edited();
}

double MeasurementSettingsViewModel::offset() const
{
    return m_measurement ? static_cast<double>(m_measurement->offset()) : 0.0;
}

void MeasurementSettingsViewModel::setOffset(double dB)
{
    if (!m_measurement || static_cast<float>(dB) == m_measurement->offset()) {
        return;
    }
    edit(tr("Change reference gain"), QStringLiteral("offset"), [&]() {
        m_measurement->setOffset(static_cast<float>(dB));
    });
    emit m_traces.edited();
}

int MeasurementSettingsViewModel::inputFilter() const
{
    return m_measurement ? static_cast<int>(m_measurement->inputFilter()) : -1;
}

void MeasurementSettingsViewModel::setInputFilter(int filter)
{
    if (!m_measurement || filter < Meta::Measurement::Z || filter > Meta::Measurement::LP200
            || filter == inputFilter()) {
        return;
    }
    edit(tr("Change input filter"), {}, [&]() {
        m_measurement->setInputFilter(static_cast<Meta::Measurement::InputFilter>(filter));
    });
    emit m_traces.edited();
}

QStringList MeasurementSettingsViewModel::inputFilterNames() const
{
    // Meta::Measurement::InputFilter's order
    return {tr("None"), tr("A-weighting"), tr("C-weighting"), tr("Notch"), tr("Band-pass 100 Hz"),
            tr("Low-pass 200 Hz")};
}

bool MeasurementSettingsViewModel::rtaOnly() const
{
    return m_traces.isRtaOnly(m_row);
}

double MeasurementSettingsViewModel::micLevel() const
{
    return m_measurement ? static_cast<double>(m_measurement->measurementPeak()) : -INFINITY;
}

double MeasurementSettingsViewModel::referenceLevel() const
{
    return m_measurement ? static_cast<double>(m_measurement->referencePeak()) : -INFINITY;
}

unsigned int MeasurementSettingsViewModel::sampleRate() const
{
    return m_measurement ? effectiveSampleRate() : 0;
}

QString MeasurementSettingsViewModel::findDelayMessage() const
{
    return m_findDelayMessage;
}

bool MeasurementSettingsViewModel::calibrationLoaded() const
{
    return m_measurement && m_measurement->calibrationLoaded();
}

bool MeasurementSettingsViewModel::useCalibration() const
{
    return m_measurement && m_measurement->calibration();
}

void MeasurementSettingsViewModel::setUseCalibration(bool use)
{
    if (!m_measurement || use == useCalibration()) {
        return;
    }
    edit(use ? tr("Use calibration") : tr("Stop using calibration"), {}, [&]() {
        m_measurement->setCalibration(use);
    });
    emit m_traces.edited();
}

void MeasurementSettingsViewModel::findDelay()
{
    setFindDelayMessage(m_traces.findDelay(m_row));
}

void MeasurementSettingsViewModel::resetAverages()
{
    if (m_measurement) {
        m_measurement->resetAverage();
    }
}

bool MeasurementSettingsViewModel::loadCalibration(const QUrl &file)
{
    if (!m_measurement) {
        return false;
    }
    bool loaded = false;
    edit(tr("Load calibration file"), {}, [&]() {
        loaded = m_measurement->loadCalibrationFile(file);
        if (loaded) {
            m_measurement->setCalibration(true);
        }
    });
    if (loaded) {
        m_traces.setCalibrationFile(m_measurement->uuid(), file.toLocalFile());
        emit m_traces.edited();
    }
    return loaded;
}

void MeasurementSettingsViewModel::edit(const QString &text, const QString &mergeKey,
                                        const std::function<void()> &change)
{
    m_traces.recordEdit({m_measurement->uuid()}, text, mergeKey, change);
}

unsigned int MeasurementSettingsViewModel::fftSize(int modeIndex)
{
    if (modeIndex < Meta::Measurement::FFT10 || modeIndex > Meta::Measurement::FFT16) {
        return 0;
    }
    return 1u << Meta::Measurement::m_FFTsizes.at(static_cast<Meta::Measurement::Mode>(modeIndex));
}

QString MeasurementSettingsViewModel::resolutionText(int modeIndex, unsigned int sampleRate)
{
    const unsigned int size = fftSize(modeIndex);
    if (!size) {
        return tr("Log time window");
    }
    const double binWidth = static_cast<double>(sampleRate) / size;
    const double windowMs = 1000.0 * size / sampleRate;
    return tr("%1-point FFT · %2 bins · %3 ms window")
        .arg(size)
        .arg(Format::frequency(binWidth), Format::number(windowMs, 0));
}

int MeasurementSettingsViewModel::resolutionOf(int modeIndex)
{
    for (int resolution = Fast; resolution <= Detailed; ++resolution) {
        if (RESOLUTION_MODES[resolution] == modeIndex) {
            return resolution;
        }
    }
    return CustomResolution;
}

int MeasurementSettingsViewModel::averagingOf(const Measurement &measurement)
{
    switch (measurement.averageType()) {
    case Meta::Measurement::Off:
        return AveragingOff;
    case Meta::Measurement::LPF:
        switch (measurement.filtersFrequency()) {
        case Filter::Frequency::OneHz:
            return Short;
        case Filter::Frequency::HalfHz:
            return Medium;
        case Filter::Frequency::FourthHz:
            return Long;
        }
        break;
    case Meta::Measurement::FIFO:
        break;
    }
    return CustomAveraging;
}

QString MeasurementSettingsViewModel::averagingText(const Measurement &measurement)
{
    switch (averagingOf(measurement)) {
    case AveragingOff:
        return tr("no averaging");
    case Short:
        return tr("short averaging");
    case Medium:
        return tr("medium averaging");
    case Long:
        return tr("long averaging");
    default:
        return tr("average of last %1").arg(measurement.average());
    }
}

QString MeasurementSettingsViewModel::windowName(int window)
{
    switch (window) {
    case WindowFunction::Rectangular:
        return tr("Rectangular");
    case WindowFunction::Hann:
        return tr("Hann");
    case WindowFunction::Hamming:
        return tr("Hamming");
    case WindowFunction::FlatTop:
        return tr("Flat top");
    case WindowFunction::BlackmanHarris:
        return tr("Blackman-Harris");
    case WindowFunction::HFT223D:
        return tr("HFT223D");
    case WindowFunction::Exponental:
        return tr("Exponential");
    default:
        return {};
    }
}

QString MeasurementSettingsViewModel::summary(const Measurement &measurement)
{
    const unsigned int rate = measurement.sampleRate() ? measurement.sampleRate() : FALLBACK_RATE;
    return QStringList{
        QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat),
        resolutionText(measurement.mode(), rate),
        Format::sampleRate(rate),
        windowName(measurement.windowFunctionType()),
        averagingText(measurement),
    }.join(QStringLiteral(" · "));
}

void MeasurementSettingsViewModel::setFindDelayMessage(const QString &message)
{
    if (m_findDelayMessage != message) {
        m_findDelayMessage = message;
        emit findDelayMessageChanged();
    }
}

unsigned int MeasurementSettingsViewModel::effectiveSampleRate() const
{
    if (m_measurement && m_measurement->sampleRate()) {
        return m_measurement->sampleRate();
    }
    if (m_measurement) {
        const auto rate = m_devices.info(m_measurement->deviceId()).defaultSampleRate();
        if (rate) {
            return rate;
        }
    }
    return FALLBACK_RATE;
}

int MeasurementSettingsViewModel::inputCount() const
{
    return static_cast<int>(inputNames().size());
}

// --- SnapshotViewModel

SnapshotViewModel::SnapshotViewModel(TracesViewModel &traces, AppearanceViewModel &appearance, QObject *parent)
    : QObject(parent), m_traces(traces), m_appearance(appearance)
{
    connect(&m_appearance, &AppearanceViewModel::metricUnitsChanged, this, &SnapshotViewModel::changed);
}

void SnapshotViewModel::setSnapshot(int row, Stored *stored)
{
    m_row = row;
    if (stored == m_stored) {
        emit changed();
        return;
    }
    for (const auto &connection : std::as_const(m_connections)) {
        disconnect(connection);
    }
    m_connections.clear();
    m_stored = stored;
    if (stored) {
        auto settingChanged = [this]() {
            emit changed();
        };
        m_connections << connect(stored, &Stored::notesChanged, this, settingChanged)
                      << connect(stored, &Stored::gainChanged, this, settingChanged)
                      << connect(stored, &Stored::delayChanged, this, settingChanged)
                      << connect(stored, &Stored::polarityChanged, this, settingChanged)
                      << connect(stored, &Stored::inverseChanged, this, settingChanged)
                      << connect(stored, &Stored::ignoreCoherenceChanged, this, settingChanged);
    }
    emit changed();
}

bool SnapshotViewModel::valid() const
{
    return !m_stored.isNull();
}

QString SnapshotViewModel::notes() const
{
    return m_stored ? m_stored->notes() : QString{};
}

void SnapshotViewModel::setNotes(const QString &notes)
{
    if (!m_stored || notes == m_stored->notes()) {
        return;
    }
    edit(tr("Change notes"), QStringLiteral("notes"), [&]() {
        m_stored->setNotes(notes);
    });
    emit m_traces.edited();
}

double SnapshotViewModel::gain() const
{
    return m_stored ? static_cast<double>(m_stored->gain()) : 0.0;
}

void SnapshotViewModel::setGain(double dB)
{
    if (!m_stored || static_cast<float>(dB) == m_stored->gain()) {
        return;
    }
    edit(tr("Change gain"), QStringLiteral("gain"), [&]() {
        m_stored->setGain(static_cast<float>(dB));
    });
    emit m_traces.edited();
}

double SnapshotViewModel::delayMs() const
{
    // Stored keeps its delay in milliseconds.
    return m_stored ? static_cast<double>(m_stored->delay()) : 0.0;
}

void SnapshotViewModel::setDelayMs(double ms)
{
    if (!m_stored || static_cast<float>(ms) == m_stored->delay()) {
        return;
    }
    edit(tr("Change delay"), QStringLiteral("delay"), [&]() {
        m_stored->setDelay(static_cast<float>(ms));
    });
    emit m_traces.edited();
}

QString SnapshotViewModel::delayText() const
{
    return m_appearance.delayText(delayMs());
}

bool SnapshotViewModel::polarity() const
{
    return m_stored && m_stored->polarity();
}

void SnapshotViewModel::setPolarity(bool invert)
{
    if (!m_stored || invert == polarity()) {
        return;
    }
    edit(tr("Change polarity"), {}, [&]() {
        m_stored->setPolarity(invert);
    });
    emit m_traces.edited();
}

bool SnapshotViewModel::flipMagnitude() const
{
    return m_stored && m_stored->inverse();
}

void SnapshotViewModel::setFlipMagnitude(bool flip)
{
    if (!m_stored || flip == flipMagnitude()) {
        return;
    }
    edit(tr("Change flip magnitude"), {}, [&]() {
        m_stored->setInverse(flip);
    });
    emit m_traces.edited();
}

bool SnapshotViewModel::ignoreCoherence() const
{
    return m_stored && m_stored->ignoreCoherence();
}

void SnapshotViewModel::setIgnoreCoherence(bool ignore)
{
    if (!m_stored || ignore == ignoreCoherence()) {
        return;
    }
    edit(tr("Change ignore coherence"), {}, [&]() {
        m_stored->setIgnoreCoherence(ignore);
    });
    emit m_traces.edited();
}

QString SnapshotViewModel::measuredWith() const
{
    return m_traces.measuredWith(m_row);
}

void SnapshotViewModel::edit(const QString &text, const QString &mergeKey, const std::function<void()> &change)
{
    m_traces.recordEdit({m_stored->uuid()}, text, mergeKey, change);
}
