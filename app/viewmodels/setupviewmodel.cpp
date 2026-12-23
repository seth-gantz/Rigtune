// SPDX-License-Identifier: GPL-3.0-or-later
#include "setupviewmodel.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <QJsonArray>

#include "appearanceviewmodel.h"
#include "audio/client.h"
#include "devicelistviewmodel.h"
#include "format.h"
#include "generatorviewmodel.h"
#include "layoutviewmodel.h"
#include "monitor/inputmonitor.h"
#include "persistence/presetstore.h"
#include "persistence/settings.h"
#include "presetsviewmodel.h"
#include "source/measurement.h"
#include "tracesviewmodel.h"

namespace {

constexpr int FIRST = 0;
constexpr int INTERFACE = 1;
constexpr int CHANNELS = 2;
constexpr int LEVEL = 3;
constexpr int DELAY = 4;
constexpr int SAVE = 5;

const double SILENCE = -std::numeric_limits<double>::infinity();

} // namespace

SetupViewModel::SetupViewModel(audio::Client &client, engine::InputMonitor &monitor, TracesViewModel &traces,
                               GeneratorViewModel &generator, DeviceListViewModel &inputs,
                               DeviceListViewModel &outputs, LayoutViewModel &layout, AppearanceViewModel &appearance,
                               Settings &settings, PresetStore &presets, QObject *parent)
    : QObject(parent),
      m_client(client),
      m_monitor(monitor),
      m_traces(traces),
      m_generator(generator),
      m_inputs(inputs),
      m_outputs(outputs),
      m_layout(layout),
      m_appearance(appearance),
      m_settings(settings),
      m_presets(presets),
      m_meters(new MeterListModel(this)),
      m_roomNoise(SILENCE)
{
    m_levelTimer.setInterval(LEVEL_INTERVAL);
    connect(&m_levelTimer, &QTimer::timeout, this, &SetupViewModel::updateLevels);

    m_roomTimer.setSingleShot(true);
    m_roomTimer.setInterval(SetupThresholds::ROOM_NOISE_MS);
    connect(&m_roomTimer, &QTimer::timeout, this, [this]() {
        // the last second's RMS, at the end of two quiet seconds
        m_roomNoise = m_monitor.level(static_cast<unsigned int>(m_micChannel)).slow;
        m_listening = false;
        emit levelChanged();
        if (m_mode == TuneSystem && m_step == LEVEL) {
            m_generator.setLevel(START_LEVEL);
            m_generator.play();
        }
    });

    m_delayTimer.setSingleShot(true);
    m_delayTimer.setInterval(DELAY_START);
    connect(&m_delayTimer, &QTimer::timeout, this, [this]() {
        const auto message = m_traces.findDelay(measurementRow());
        if (!message.isEmpty()) {
            m_finding = false;
            m_clearPeak = false;
            m_delayMessage = tr("Couldn't find a clear peak. Turn the test signal up, or check that the mic is "
                                "in front of the speaker.");
            emit delayChanged();
        }
    });
    connect(&m_traces, &TracesViewModel::delayFound, this, [this](const QUuid &uuid) {
        if (uuid == m_measurement && m_finding) {
            m_finding = false;
            m_clearPeak = true;
            m_delayMessage.clear();
            emit delayChanged();
            emit stateChanged();
        }
    });
    connect(&m_traces, &TracesViewModel::delayNotFound, this, [this](const QUuid &uuid) {
        if (uuid == m_measurement && m_finding) {
            m_finding = false;
            m_clearPeak = false;
            m_delayMessage = tr("Couldn't find a clear peak. Turn the test signal up, or check that the mic is "
                                "in front of the speaker.");
            emit delayChanged();
            emit stateChanged();
        }
    });

    connect(&m_inputs, &DeviceListViewModel::devicesChanged, this, [this]() {
        if (m_open && (m_deviceId.isEmpty() || m_inputs.indexOf(m_deviceId) < 0)) {
            chooseDefaultDevice();
        }
        emit deviceChanged();
        emit stateChanged();
    });
    connect(&m_monitor, &engine::InputMonitor::formatChanged, this, &SetupViewModel::formatChanged);
    connect(&m_monitor, &engine::InputMonitor::openChanged, this, &SetupViewModel::formatChanged);
    connect(&m_appearance, &AppearanceViewModel::metricUnitsChanged, this, &SetupViewModel::delayChanged);
}

SetupViewModel::~SetupViewModel() = default;

// --- navigation

bool SetupViewModel::isOpen() const
{
    return m_open;
}

int SetupViewModel::step() const
{
    return m_step;
}

bool SetupViewModel::firstRun() const
{
    return m_firstRun;
}

int SetupViewModel::mode() const
{
    return m_mode;
}

void SetupViewModel::setMode(int mode)
{
    if ((mode != TuneSystem && mode != MeasureOnly) || mode == m_mode) {
        return;
    }
    m_mode = mode;
    emit modeChanged();
    emit channelsChanged();
    emit stateChanged();
}

QStringList SetupViewModel::stepNames() const
{
    if (m_mode == MeasureOnly) {
        return {tr("Interface"), tr("Mic"), tr("Level"), tr("Save")};
    }
    return {tr("Interface"), tr("Channels"), tr("Level"), tr("Delay"), tr("Save")};
}

QList<int> SetupViewModel::stepNumbers() const
{
    if (m_mode == MeasureOnly) {
        return {INTERFACE, CHANNELS, LEVEL, SAVE};
    }
    return {INTERFACE, CHANNELS, LEVEL, DELAY, SAVE};
}

int SetupViewModel::visitedStep() const
{
    return m_visited;
}

bool SetupViewModel::canGoBack() const
{
    return m_step > (m_firstRun ? FIRST : INTERFACE);
}

bool SetupViewModel::canGoNext() const
{
    switch (m_step) {
    case INTERFACE:
        return !m_deviceId.isEmpty() && m_inputs.indexOf(m_deviceId) >= 0;
    case CHANNELS:
        return channelsError().isEmpty();
    case DELAY:
        return !m_finding;
    default:
        return true;
    }
}

bool SetupViewModel::canSkip() const
{
    // Choosing the interface and the inputs is the point of Setup.
    return m_step == LEVEL || m_step == DELAY;
}

QString SetupViewModel::nextText() const
{
    return m_step == SAVE ? tr("Finish") : tr("Next");
}

void SetupViewModel::start(bool firstRun)
{
    m_firstRun = firstRun;
    m_open = true;
    m_visited = firstRun ? FIRST : INTERFACE;
    m_roomNoise = SILENCE;
    m_verdicts = false;
    m_finding = false;
    m_clearPeak = false;
    m_delayMessage.clear();

    // Start from the selected live measurement, if there is one.
    m_measurement = {};
    const int current = m_traces.currentIndex();
    if (auto *measurement = m_traces.measurement(current)) {
        m_measurement = measurement->uuid();
        m_deviceId = measurement->deviceId();
        m_micChannel = static_cast<int>(measurement->dataChanel());
        const int inputs = static_cast<int>(m_inputs.inputChannels(m_deviceId).size());
        m_internalReference = static_cast<int>(measurement->referenceChanel()) >= inputs;
        m_referenceChannel = m_internalReference ? (m_micChannel == 0 ? 1 : 0)
                                                 : static_cast<int>(measurement->referenceChanel());
        m_mode = m_traces.isRtaOnly(current) ? MeasureOnly : TuneSystem;
    }
    if (m_deviceId.isEmpty() || m_inputs.indexOf(m_deviceId) < 0) {
        chooseDefaultDevice();
    }
    // The test signal's output as Setup left it for that measurement.
    // Without one, Same interface (DESIGN.md §6.1): the generator starts on
    // the system's default output, which is nobody's choice.
    m_outputDeviceId.clear();
    if (!m_measurement.isNull() && m_outputs.indexOf(m_generator.deviceId()) >= 0) {
        m_outputDeviceId = m_generator.deviceId() == m_deviceId ? QString{} : m_generator.deviceId();
        const auto channels = m_generator.outputChannels();
        m_outputChannels.clear();
        for (int i = 0; i < outputNames().size(); ++i) {
            m_outputChannels.append(channels.contains(i));
        }
    }
    m_presetName.clear();   // named when step 5 opens
    m_presetNameChosen = false;
    m_resumeSignal = false;
    m_step = firstRun ? FIRST : INTERFACE;
    emit openChanged();
    emit modeChanged();
    emit deviceChanged();
    emit channelsChanged();
    emit levelChanged();
    emit delayChanged();
    emit saveChanged();
    enterStep(m_step);
}

void SetupViewModel::next()
{
    if (!m_open || !canGoNext()) {
        return;
    }
    if (m_step == SAVE) {
        leaveStep(m_step, true);
        finishSetup();
        return;
    }
    const int to = nextStep(m_step);
    leaveStep(m_step, true);
    enterStep(to);
}

void SetupViewModel::back()
{
    if (!m_open || !canGoBack()) {
        return;
    }
    const int to = previousStep(m_step);
    leaveStep(m_step, false);
    enterStep(to);
}

void SetupViewModel::skip()
{
    if (!m_open || !canSkip()) {
        return;
    }
    if (m_step == DELAY) {
        // §6.4: skipping leaves the delay at 0.
        m_delayTimer.stop();
        m_finding = false;
        if (auto *measurement = m_traces.measurement(measurementRow())) {
            measurement->setDelay(0);
        }
    }
    const int to = nextStep(m_step);
    leaveStep(m_step, false);
    enterStep(to);
}

void SetupViewModel::goToStep(int step)
{
    if (!m_open || step == m_step || step > m_visited || !stepNumbers().contains(step)) {
        return;
    }
    if (step > m_step && !canGoNext()) {
        return;
    }
    leaveStep(m_step, step > m_step);
    enterStep(step);
}

void SetupViewModel::close()
{
    if (!m_open) {
        return;
    }
    leaveStep(m_step, false);
    m_generator.stop();
    m_monitor.close();
    m_levelTimer.stop();
    m_open = false;
    emit openChanged();
}

int SetupViewModel::nextStep(int from) const
{
    const auto steps = stepNumbers();
    for (int step : steps) {
        if (step > from) {
            return step;
        }
    }
    return SAVE;
}

int SetupViewModel::previousStep(int from) const
{
    const auto steps = stepNumbers();
    for (auto it = steps.crbegin(); it != steps.crend(); ++it) {
        if (*it < from) {
            return *it;
        }
    }
    return m_firstRun ? FIRST : INTERFACE;
}

void SetupViewModel::enterStep(int step)
{
    m_step = step;
    m_visited = std::max(m_visited, step);
    switch (step) {
    case CHANNELS:
        openMonitor();
        m_levelTimer.start();
        break;
    case LEVEL:
        openMonitor();
        m_monitor.resetClip();
        m_levelTimer.start();
        startRoomNoise();
        break;
    case DELAY:
        startDelay();
        break;
    case SAVE:
        m_levelTimer.stop();
        // §6.5: "Interface name", or "Interface name (2)" if taken
        if (!m_presetNameChosen) {
            m_presetName = m_presets.uniqueName(PresetStore::IO, m_inputs.nameOf(m_deviceId));
            emit saveChanged();
        }
        // Finish starts the signal again if it was playing (§6.5, D49).
        m_resumeSignal = m_mode == TuneSystem && m_generator.playing();
        break;
    default:
        m_levelTimer.stop();
        break;
    }
    // The signal plays only in steps 3 and 4 (§6).
    if (step != LEVEL && step != DELAY) {
        m_generator.stop();
    }
    emit stepChanged();
    emit stateChanged();
}

void SetupViewModel::leaveStep(int step, bool forward)
{
    switch (step) {
    case CHANNELS:
        if (forward) {
            applyChannels();
        }
        break;
    case LEVEL:
        m_roomTimer.stop();
        m_listening = false;
        break;
    case DELAY:
        m_delayTimer.stop();
        m_finding = false;
        // Step 4 ran the measurement; measuring starts at Finish.
        if (!m_traces.measuring()) {
            if (auto *measurement = m_traces.measurement(measurementRow())) {
                measurement->setActive(false);
            }
        }
        break;
    default:
        break;
    }
}

// --- ① interface

DeviceListViewModel *SetupViewModel::inputDevices() const
{
    return &m_inputs;
}

DeviceListViewModel *SetupViewModel::outputDevices() const
{
    return &m_outputs;
}

bool SetupViewModel::searching() const
{
    return m_inputs.rowCount() == 0;
}

QString SetupViewModel::deviceId() const
{
    return m_deviceId;
}

void SetupViewModel::setDeviceId(const QString &id)
{
    if (id == m_deviceId) {
        return;
    }
    m_deviceId = id;
    resetChannels();
    m_presetName = m_inputs.nameOf(id);
    if (m_monitor.isOpen()) {
        openMonitor();
    }
    emit deviceChanged();
    emit channelsChanged();
    emit saveChanged();
    emit stateChanged();
}

QString SetupViewModel::deviceSummary() const
{
    return m_deviceId.isEmpty() ? QString{} : DeviceListViewModel::summary(m_inputs.info(m_deviceId));
}

QStringList SetupViewModel::drivers() const
{
    return m_inputs.drivers();
}

QStringList SetupViewModel::driverNames() const
{
    // the trademark sign on its first use (ARCHITECTURE.md §8)
    QStringList names = drivers();
    for (auto &name : names) {
        if (name == QLatin1String("ASIO")) {
            name = QStringLiteral("ASIO\u00AE");
        }
    }
    return names;
}

QString SetupViewModel::driver() const
{
    if (!m_deviceId.isEmpty() && m_inputs.indexOf(m_deviceId) >= 0) {
        return m_inputs.info(m_deviceId).pluginName();
    }
    const auto list = drivers();
    return list.contains(m_driver) ? m_driver : list.value(0);
}

void SetupViewModel::setDriver(const QString &driver)
{
    if (driver == this->driver()) {
        return;
    }
    m_driver = driver;
    QString first;
    for (int row = 0; row < m_inputs.rowCount() && first.isEmpty(); ++row) {
        const auto id = m_inputs.idAt(row);
        if (m_inputs.info(id).pluginName() == driver) {
            first = id;
        }
    }
    if (first == m_deviceId) {
        emit deviceChanged();
    } else {
        setDeviceId(first);
    }
}

QVariantList SetupViewModel::driverDevices() const
{
    const auto chosen = driver();
    QVariantList list;
    for (int row = 0; row < m_inputs.rowCount(); ++row) {
        const auto id = m_inputs.idAt(row);
        if (m_inputs.info(id).pluginName() == chosen) {
            list << QVariantMap{{QStringLiteral("deviceId"), id}, {QStringLiteral("name"), m_inputs.nameOf(id)}};
        }
    }
    return list;
}

bool SetupViewModel::asioLogo() const
{
#ifdef USE_ASIO
    return drivers().size() > 1 && drivers().contains(QStringLiteral("ASIO"));
#else
    return false;
#endif
}

QString SetupViewModel::outputDeviceId() const
{
    return m_outputDeviceId;
}

void SetupViewModel::setOutputDeviceId(const QString &id)
{
    const QString value = id == m_deviceId ? QString{} : id;
    if (value == m_outputDeviceId) {
        return;
    }
    m_outputDeviceId = value;
    m_outputChannels.clear();
    for (int i = 0; i < outputNames().size(); ++i) {
        m_outputChannels.append(i == 0);
    }
    emit deviceChanged();
    emit channelsChanged();
    emit stateChanged();
}

QVariantList SetupViewModel::sampleRates() const
{
    QVariantList list;
    if (m_deviceId.isEmpty()) {
        return list;
    }
    auto rates = m_client.sampleRates(m_deviceId);
    if (rates.isEmpty() && sampleRate() > 0) {
        rates.append(static_cast<unsigned int>(sampleRate()));
    }
    for (auto rate : std::as_const(rates)) {
        list.append(QVariantMap{{"rate", rate}, {"text", Format::sampleRate(rate)}});
    }
    return list;
}

int SetupViewModel::sampleRate() const
{
    return m_deviceId.isEmpty() ? 0 : static_cast<int>(m_client.deviceInputFormat(m_deviceId).sampleRate);
}

void SetupViewModel::setSampleRate(int rate)
{
    if (rate <= 0 || rate == sampleRate() || !m_client.setSampleRate(m_deviceId, static_cast<unsigned int>(rate))) {
        return;
    }
    if (m_monitor.isOpen()) {
        openMonitor();   // streams take the rate when they open
    }
    emit deviceChanged();
}

bool SetupViewModel::canSetSampleRate() const
{
    return !m_deviceId.isEmpty() && m_client.canSetSampleRate(m_deviceId);
}

QString SetupViewModel::bufferText() const
{
    const unsigned int frames = m_monitor.isOpen() ? m_monitor.bufferSize() : 0;
    const unsigned int rate = m_monitor.isOpen() ? m_monitor.format().sampleRate : 0;
    if (!frames || !rate) {
        return {};
    }
    return tr("%1 samples (%2 ms)").arg(frames).arg(Format::number(1000.0 * frames / rate, 1));
}

QStringList SetupViewModel::presetNames() const
{
    return m_presets.names(PresetStore::IO);
}

void SetupViewModel::applyPreset(const QString &name)
{
    const auto preset = m_presets.load(PresetStore::IO, name);
    if (preset.isEmpty()) {
        return;
    }
    const auto device = preset.value("deviceId").toString();
    if (m_inputs.indexOf(device) >= 0) {
        setDeviceId(device);
    }
    setMode(preset.value("measureOnly").toBool() ? MeasureOnly : TuneSystem);
    if (preset.contains("sampleRate")) {
        setSampleRate(preset.value("sampleRate").toInt());
    }
    const auto output = preset.value("outputDeviceId").toString();
    if (output.isEmpty() || m_outputs.indexOf(output) >= 0) {
        setOutputDeviceId(output);
    }
    m_micChannel = std::clamp(preset.value("micChannel").toInt(m_micChannel), 0,
                              std::max(0, static_cast<int>(inputNames().size()) - 1));
    m_internalReference = preset.value("internalReference").toBool(m_internalReference);
    m_referenceChannel = std::clamp(preset.value("referenceChannel").toInt(m_referenceChannel), 0,
                                    std::max(0, static_cast<int>(inputNames().size()) - 1));
    const auto outputs = preset.value("outputs").toArray();
    if (!outputs.isEmpty()) {
        for (int i = 0; i < m_outputChannels.size(); ++i) {
            m_outputChannels[i] = false;
        }
        for (const auto &value : outputs) {
            const int channel = value.toInt(-1);
            if (channel >= 0 && channel < m_outputChannels.size()) {
                m_outputChannels[channel] = true;
            }
        }
    }
    const auto calibration = preset.value("calibrationFile").toString();
    if (!calibration.isEmpty()) {
        m_calibrationFile = calibration;
    }
    m_presetGain = PresetsViewModel::levelOf(preset, "gain");
    m_presetOffset = PresetsViewModel::levelOf(preset, "offset");
    m_presetName = name;
    m_presetNameChosen = true;
    emit channelsChanged();
    emit saveChanged();
    emit stateChanged();
}

// --- ② channels

QStringList SetupViewModel::inputNames() const
{
    return m_inputs.inputChannels(m_deviceId);
}

QStringList SetupViewModel::outputNames() const
{
    return m_outputs.outputChannels(m_outputDeviceId.isEmpty() ? m_deviceId : m_outputDeviceId);
}

int SetupViewModel::micChannel() const
{
    return m_micChannel;
}

void SetupViewModel::setMicChannel(int channel)
{
    if (channel < 0 || channel == m_micChannel) {
        return;
    }
    m_micChannel = channel;
    emit channelsChanged();
    emit stateChanged();
}

int SetupViewModel::referenceChannel() const
{
    return m_referenceChannel;
}

void SetupViewModel::setReferenceChannel(int channel)
{
    if (channel < 0 || channel == m_referenceChannel) {
        return;
    }
    m_referenceChannel = channel;
    emit channelsChanged();
    emit stateChanged();
}

bool SetupViewModel::internalReference() const
{
    return m_internalReference;
}

void SetupViewModel::setInternalReference(bool internal)
{
    if (internal == m_internalReference) {
        return;
    }
    m_internalReference = internal;
    emit channelsChanged();
    emit stateChanged();
}

QVariantList SetupViewModel::outputs() const
{
    QVariantList list;
    for (bool on : m_outputChannels) {
        list.append(on);
    }
    return list;
}

void SetupViewModel::setOutputs(const QVariantList &outputs)
{
    QList<bool> values;
    for (const auto &value : outputs) {
        values.append(value.toBool());
    }
    if (values == m_outputChannels) {
        return;
    }
    m_outputChannels = values;
    emit channelsChanged();
    emit stateChanged();
}

QString SetupViewModel::channelsError() const
{
    if (m_mode == TuneSystem) {
        if (!m_internalReference && m_micChannel == m_referenceChannel) {
            return tr("The mic and the reference must be different inputs.");
        }
        if (std::none_of(m_outputChannels.cbegin(), m_outputChannels.cend(), [](bool on) { return on; })) {
            return tr("Choose at least one output for the test signal.");
        }
    }
    return {};
}

QString SetupViewModel::calibrationFile() const
{
    return m_calibrationFile;
}

bool SetupViewModel::setCalibrationFile(const QUrl &file)
{
    if (!file.isLocalFile()) {
        return false;
    }
    m_calibrationFile = file.toLocalFile();
    emit channelsChanged();
    return true;
}

MeterListModel *SetupViewModel::meters() const
{
    return m_meters;
}

void SetupViewModel::applyChannels()
{
    MeasurementConfig config;
    config.deviceId = m_deviceId;
    config.micChannel = static_cast<unsigned int>(m_micChannel);
    config.referenceChannel = m_mode == MeasureOnly ? MeasurementConfig::NO_REFERENCE
                              : m_internalReference ? MeasurementConfig::INTERNAL_REFERENCE
                                                    : m_referenceChannel;

    int row = measurementRow();
    auto *measurement = m_traces.measurement(row);
    if (!measurement) {
        row = m_traces.addMeasurement(config);
        measurement = m_traces.measurement(row);
        if (!measurement) {
            return;
        }
        m_measurement = measurement->uuid();
        m_traces.select(row);
    } else {
        measurement->setDeviceId(config.deviceId);
        measurement->setDataChanel(config.micChannel);
        const int inputs = static_cast<int>(inputNames().size());
        measurement->setReferenceChanel(static_cast<unsigned int>(config.referenceChannel >= 0 ? config.referenceChannel
                                                                                               : inputs));
        m_traces.setRtaOnly(row, config.referenceChannel == MeasurementConfig::NO_REFERENCE);
    }
    if (!m_calibrationFile.isEmpty()) {
        if (measurement->loadCalibrationFile(QUrl::fromLocalFile(m_calibrationFile))) {
            measurement->setCalibration(true);
            m_traces.setCalibrationFile(measurement->uuid(), m_calibrationFile);
        }
    }
    // once: Calibrate SPL in step ④ sets the gain after this
    if (m_presetGain) {
        measurement->setGain(*std::exchange(m_presetGain, std::nullopt));
    }
    if (m_presetOffset) {
        measurement->setOffset(*std::exchange(m_presetOffset, std::nullopt));
    }
    if (m_mode == TuneSystem) {
        m_generator.setDeviceId(m_outputDeviceId.isEmpty() ? m_deviceId : m_outputDeviceId);
        QList<int> channels;
        for (int i = 0; i < m_outputChannels.size(); ++i) {
            if (m_outputChannels.at(i)) {
                channels.append(i);
            }
        }
        m_generator.setOutputChannels(channels);
    }
    if (m_impulse) {
        m_impulse->setSource(m_traces.source(row));
    } else {
        m_impulse = new Charts::ChartTrace(m_traces.source(row), this);
        m_impulse->setName(tr("Impulse"));
        m_impulse->setColor(m_appearance.slotColor(0));
    }
    emit delayChanged();
    emit m_traces.edited();
}

void SetupViewModel::resetChannels()
{
    const auto inputs = inputNames().size();
    m_micChannel = 0;
    m_referenceChannel = inputs > 1 ? 1 : 0;
    m_internalReference = inputs < 2;
    m_outputChannels.clear();
    for (int i = 0; i < outputNames().size(); ++i) {
        m_outputChannels.append(i == 0);
    }
}

void SetupViewModel::chooseDefaultDevice()
{
    // the first device of the chosen backend, else the first of all
    m_deviceId = m_inputs.rowCount() > 0 ? m_inputs.idAt(0) : QString{};
    for (int row = 0; row < m_inputs.rowCount(); ++row) {
        const auto id = m_inputs.idAt(row);
        if (m_inputs.info(id).pluginName() == m_driver) {
            m_deviceId = id;
            break;
        }
    }
    resetChannels();
}

void SetupViewModel::openMonitor()
{
    if (m_deviceId.isEmpty()) {
        return;
    }
    m_monitor.open(m_deviceId);
    emit formatChanged();
}

// --- ③ level

bool SetupViewModel::listening() const
{
    return m_listening;
}

double SetupViewModel::roomNoise() const
{
    return m_roomNoise;
}

QString SetupViewModel::roomNoiseText() const
{
    return Format::dB(m_roomNoise);
}

double SetupViewModel::micPeak() const
{
    return m_monitor.level(static_cast<unsigned int>(m_micChannel)).peak;
}

double SetupViewModel::referencePeak() const
{
    return m_monitor.level(static_cast<unsigned int>(m_referenceChannel)).peak;
}

QString SetupViewModel::micLevelText() const
{
    return Format::dB(micPeak());
}

QString SetupViewModel::referenceLevelText() const
{
    return Format::dB(referencePeak());
}

int SetupViewModel::micStatus() const
{
    return m_verdicts ? static_cast<int>(m_micVerdict.status) : -1;
}

QString SetupViewModel::micMessage() const
{
    return m_verdicts ? m_micVerdict.text : QString{};
}

int SetupViewModel::referenceStatus() const
{
    return m_verdicts ? static_cast<int>(m_referenceVerdict.status) : -1;
}

QString SetupViewModel::referenceMessage() const
{
    return m_verdicts ? m_referenceVerdict.text : QString{};
}

GeneratorViewModel *SetupViewModel::generator() const
{
    return &m_generator;
}

void SetupViewModel::startRoomNoise()
{
    m_generator.stop();
    m_verdicts = false;
    m_roomNoise = SILENCE;
    m_listening = true;
    emit levelChanged();
    m_roomTimer.start();
}

void SetupViewModel::updateLevels()
{
    // ② meters for every input; ③ the verdicts
    const auto names = inputNames();
    const auto levels = m_monitor.levels();
    QList<MeterListModel::Meter> meters;
    for (int channel = 0; channel < names.size(); ++channel) {
        MeterListModel::Meter meter;
        meter.channel = channel;
        meter.name = names.at(channel);
        if (channel < levels.size()) {
            meter.peak = levels.at(channel).peak;
            meter.slow = levels.at(channel).slow;
            meter.clipped = levels.at(channel).clipped;
        }
        meters.append(meter);
    }
    m_meters->setMeters(meters);

    if (m_step == LEVEL && !m_listening && m_mode == TuneSystem) {
        const auto mic = m_monitor.level(static_cast<unsigned int>(m_micChannel));
        const auto reference = m_monitor.level(static_cast<unsigned int>(m_referenceChannel));
        const auto micName = MeterListModel::label(m_micChannel);
        m_micVerdict = SetupThresholds::mic(mic.peak, mic.slow, m_roomNoise, mic.clipped, micName);
        if (m_internalReference) {
            m_referenceVerdict = {SetupThresholds::Status::Good, tr("Good")};
        } else {
            int firstOutput = 0;
            while (firstOutput < m_outputChannels.size() && !m_outputChannels.at(firstOutput)) {
                ++firstOutput;
            }
            m_referenceVerdict = SetupThresholds::reference(reference.peak, reference.clipped,
                                                            tr("Out %1").arg(firstOutput + 1),
                                                            MeterListModel::label(m_referenceChannel));
        }
        m_verdicts = true;
    } else if (m_step == LEVEL && !m_listening) {
        // Measure only: the room level, no verdicts (§6.3)
        m_roomNoise = m_monitor.level(static_cast<unsigned int>(m_micChannel)).slow;
    }
    emit levelChanged();
}

// --- ④ delay

bool SetupViewModel::finding() const
{
    return m_finding;
}

bool SetupViewModel::clearPeak() const
{
    return m_clearPeak;
}

int SetupViewModel::delaySamples() const
{
    auto *measurement = m_traces.measurement(measurementRow());
    return measurement ? measurement->delay() : 0;
}

QString SetupViewModel::delayText() const
{
    auto *measurement = m_traces.measurement(measurementRow());
    if (!measurement || !measurement->sampleRate()) {
        return {};
    }
    return tr("%1 ms").arg(Format::number(1000.0 * measurement->delay() / measurement->sampleRate(), 2));
}

QString SetupViewModel::distanceText() const
{
    auto *measurement = m_traces.measurement(measurementRow());
    if (!measurement || !measurement->sampleRate()) {
        return {};
    }
    const double ms = 1000.0 * measurement->delay() / measurement->sampleRate();
    // the user's unit, then the other in brackets (§6.4)
    const double metres = ms / 1000.0 * 343.0;
    const auto m = tr("%1 m").arg(Format::number(metres, 2));
    const auto ft = tr("%1 ft").arg(Format::number(metres / 0.3048, 1));
    return tr("≈ %1 (%2) from the speaker").arg(m_appearance.metricUnits() ? m : ft, m_appearance.metricUnits() ? ft : m);
}

QString SetupViewModel::delayMessage() const
{
    return m_delayMessage;
}

Charts::ChartTrace *SetupViewModel::impulseTrace() const
{
    return m_impulse.data();
}

void SetupViewModel::findAgain()
{
    if (m_step == DELAY) {
        startDelay();
    }
}

void SetupViewModel::startDelay()
{
    auto *measurement = m_traces.measurement(measurementRow());
    if (!measurement) {
        m_finding = false;
        m_clearPeak = false;
        m_delayMessage = tr("Couldn't find a clear peak. Turn the test signal up, or check that the mic is in front "
                            "of the speaker.");
        emit delayChanged();
        return;
    }
    if (!m_generator.playing()) {
        m_generator.play();
    }
    measurement->setActive(true);
    resetAveragesWhenSteady();
    m_finding = true;
    m_clearPeak = false;
    m_delayMessage.clear();
    m_delayTimer.start();
    connect(measurement, &Measurement::delayChanged, this, &SetupViewModel::delayChanged, Qt::UniqueConnection);
    emit delayChanged();
    emit stateChanged();
}

// --- ⑤ save

QString SetupViewModel::presetName() const
{
    return m_presetName;
}

void SetupViewModel::setPresetName(const QString &name)
{
    if (name == m_presetName) {
        return;
    }
    m_presetName = name;
    m_presetNameChosen = true;
    emit saveChanged();
}

bool SetupViewModel::useAtStart() const
{
    return m_useAtStart;
}

void SetupViewModel::setUseAtStart(bool use)
{
    if (use == m_useAtStart) {
        return;
    }
    m_useAtStart = use;
    emit saveChanged();
}

QJsonObject SetupViewModel::preset() const
{
    QJsonArray outputs;
    for (int i = 0; i < m_outputChannels.size(); ++i) {
        if (m_outputChannels.at(i)) {
            outputs.append(i);
        }
    }
    QJsonObject preset{
        {"deviceId", m_deviceId},
        {"deviceName", m_inputs.nameOf(m_deviceId)},
        {"sampleRate", sampleRate()},
        {"measureOnly", m_mode == MeasureOnly},
        {"outputDeviceId", m_outputDeviceId},
        {"micChannel", m_micChannel},
        {"referenceChannel", m_referenceChannel},
        {"internalReference", m_internalReference},
        {"outputs", outputs},
        {"calibrationFile", m_calibrationFile},
        {"delay", delaySamples()},
    };
    // §13: the SPL calibration and the reference gain go with the inputs
    if (const auto *measurement = m_traces.measurement(measurementRow())) {
        preset["gain"] = measurement->gain();
        preset["offset"] = measurement->offset();
    }
    return preset;
}

void SetupViewModel::finishSetup()
{
    const auto name = m_presetName.trimmed().isEmpty() ? m_inputs.nameOf(m_deviceId) : m_presetName.trimmed();
    if (!name.isEmpty()) {
        m_presets.save(PresetStore::IO, name, preset());
        emit presetsChanged();
    }
    m_settings.setSetupDone(true);
    m_settings.setStartupPreset(m_useAtStart ? name : QString{});
    m_layout.setLayout(m_mode == MeasureOnly ? LayoutViewModel::RtaSpl : LayoutViewModel::TransferFunction);
    const int row = measurementRow();
    if (row >= 0) {
        m_traces.select(row);
    }
    m_monitor.close();
    m_levelTimer.stop();
    m_open = false;
    m_traces.startAll();
    // §6.5: the transfer function is the next thing to look at
    if (m_resumeSignal) {
        m_generator.play();
    }
    resetAveragesWhenSteady();
    emit openChanged();
    emit finished();
}

// D58: the engine's magnitude is an LPF average of every frame's
// |data| / |reference|, so the seconds of step 3's room noise (no
// reference at all) and of each fade-in (the signal below the mic's noise)
// stay in it for tens of seconds. Setup restarts the averages once the
// signal is steady: as step 4 starts, for the delay finder, and after
// Finish, with the delay applied.
void SetupViewModel::resetAveragesWhenSteady()
{
    QObject::disconnect(m_steady);
    const QUuid uuid = m_measurement;
    auto reset = [this, uuid]() {
        m_traces.resetAverage(m_traces.rowOf(uuid));
    };
    if (!m_generator.fading()) {
        reset();
        return;
    }
    m_steady = connect(&m_generator, &GeneratorViewModel::fadingChanged, this, [this, reset]() {
        if (!m_generator.fading()) {
            QObject::disconnect(m_steady);
            reset();
        }
    });
}

QUuid SetupViewModel::measurementUuid() const
{
    return m_measurement;
}

int SetupViewModel::measurementRow() const
{
    return m_measurement.isNull() ? -1 : m_traces.rowOf(m_measurement);
}
