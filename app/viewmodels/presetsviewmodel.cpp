// SPDX-License-Identifier: GPL-3.0-or-later
#include "presetsviewmodel.h"

#include <cmath>

#include <QFileInfo>
#include <QJsonArray>

#include "audio/client.h"
#include "devicelistviewmodel.h"
#include "generatorviewmodel.h"
#include "layoutviewmodel.h"
#include "persistence/osmfile.h"
#include "persistence/presetstore.h"
#include "persistence/settings.h"
#include "source/measurement.h"
#include "splviewmodel.h"
#include "tracesviewmodel.h"

namespace {

// An analysis preset's keys: a measurement's own, as sessions and .osm
// files write them, so OsmFile checks them the same way.
const QString MODE = QStringLiteral("mode");
const QString WINDOW = QStringLiteral("window.type");
const QString AVERAGE_TYPE = QStringLiteral("averageType");
const QString AVERAGE = QStringLiteral("average");
const QString FILTERS_FREQUENCY = QStringLiteral("filtersFrequency");
const QString INPUT_FILTER = QStringLiteral("inputFilters");
const QString SMOOTHING = QStringLiteral("smoothing");

// OsmFile's limits (osmfile.cpp): OSM's delay field, and the highest rate
// current interfaces offer.
constexpr double MAX_DELAY = 96000;
constexpr double MAX_SAMPLE_RATE = 768000;

// absent, or a whole number in [min, max]
bool intOrAbsent(const QJsonValue &value, double min, double max)
{
    if (value.isUndefined()) {
        return true;
    }
    const double number = value.toDouble(std::nan(""));
    return value.isDouble() && number == std::floor(number) && number >= min && number <= max;
}

QString quoted(const QString &name)
{
    return QStringLiteral("'%1'").arg(name);
}

} // namespace

PresetsViewModel::PresetsViewModel(PresetStore &store, Settings &settings, audio::Client &audio,
                                   TracesViewModel &traces, LayoutViewModel &layout, SplViewModel &spl,
                                   GeneratorViewModel &generator, DeviceListViewModel &inputs, QObject *parent)
    : QObject(parent),
      m_store(store),
      m_settings(settings),
      m_audio(audio),
      m_traces(traces),
      m_layout(layout),
      m_spl(spl),
      m_generator(generator),
      m_inputs(inputs)
{
    connect(&m_traces, &TracesViewModel::selectionChanged, this, &PresetsViewModel::followSelection);
    connect(&m_traces, &TracesViewModel::countChanged, this, &PresetsViewModel::followSelection);
    connect(&m_traces, &QAbstractItemModel::modelReset, this, &PresetsViewModel::followSelection);
    connect(&m_layout, &LayoutViewModel::smoothingChanged, this, &PresetsViewModel::currentAnalysisChanged);
    connect(this, &PresetsViewModel::changed, this, &PresetsViewModel::currentAnalysisChanged);
    followSelection();
}

PresetsViewModel::~PresetsViewModel()
{
    for (const auto &connection : std::as_const(m_connections)) {
        disconnect(connection);
    }
}

QString PresetsViewModel::kindKey(int kind)
{
    switch (kind) {
    case Io: return QString::fromLatin1(PresetStore::IO);
    case Layout: return QString::fromLatin1(PresetStore::LAYOUT);
    case Analysis: return QString::fromLatin1(PresetStore::ANALYSIS);
    }
    return {};
}

QStringList PresetsViewModel::ioNames() const
{
    return m_store.names(kindKey(Io));
}

QStringList PresetsViewModel::layoutNames() const
{
    return m_store.names(kindKey(Layout));
}

QStringList PresetsViewModel::analysisNames() const
{
    return QStringList{tr("Default")} + m_store.names(kindKey(Analysis));
}

QString PresetsViewModel::startupPreset() const
{
    return m_settings.startupPreset();
}

void PresetsViewModel::setStartupPreset(const QString &name)
{
    if (name != m_settings.startupPreset()) {
        m_settings.setStartupPreset(name);
        emit changed();
    }
}

QString PresetsViewModel::currentAnalysis() const
{
    const auto *measurement = m_traces.measurement(selectedLiveRow());
    if (!measurement) {
        return {};
    }
    const auto now = analysisOf(*measurement, m_layout.smoothing());
    if (!m_lastAnalysis.isEmpty()) {
        const auto last = preset(Analysis, m_lastAnalysis);
        if (!last.isEmpty() && sameAnalysis(now, last)) {
            return m_lastAnalysis;
        }
    }
    for (const auto &name : analysisNames()) {
        const auto values = preset(Analysis, name);
        if (!values.isEmpty() && sameAnalysis(now, values)) {
            return name;
        }
    }
    return {};
}

bool PresetsViewModel::hasMeasurement() const
{
    return selectedLiveRow() >= 0;
}

// --- managing

QStringList PresetsViewModel::savedNames(int kind) const
{
    return m_store.names(kindKey(kind));
}

bool PresetsViewModel::isBuiltIn(int kind, const QString &name) const
{
    const auto same = [&name](const QString &builtIn) {
        return name.trimmed().compare(builtIn, Qt::CaseInsensitive) == 0;
    };
    if (kind == Analysis) {
        return same(tr("Default"));
    }
    if (kind == Layout) {
        const auto names = m_layout.layoutNames();
        return std::any_of(names.cbegin(), names.cend(), same);
    }
    return false;
}

bool PresetsViewModel::exists(int kind, const QString &name) const
{
    return isBuiltIn(kind, name) || m_store.contains(kindKey(kind), name.trimmed());
}

QString PresetsViewModel::nameProblem(int kind, const QString &name, const QString &renaming) const
{
    const auto trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return tr("Type a name.");
    }
    if (isBuiltIn(kind, trimmed)) {
        return tr("A built-in preset has this name.");
    }
    if (!renaming.isEmpty() && trimmed != renaming && m_store.contains(kindKey(kind), trimmed)) {
        return tr("A preset with this name already exists.");
    }
    return {};
}

QString PresetsViewModel::uniqueName(int kind, const QString &base) const
{
    const auto trimmed = base.trimmed();
    if (!exists(kind, trimmed)) {
        return trimmed;
    }
    for (int n = 2;; ++n) {
        const auto name = QStringLiteral("%1 (%2)").arg(trimmed).arg(n);
        if (!exists(kind, name)) {
            return name;
        }
    }
}

QString PresetsViewModel::suggestedName(int kind) const
{
    switch (kind) {
    case Io: {
        const auto *measurement = m_traces.measurement(liveRow());
        const auto device = measurement ? m_inputs.nameOf(measurement->deviceId()) : QString{};
        return uniqueName(kind, device.isEmpty() ? tr("I/O") : device);
    }
    case Layout:
        return uniqueName(kind, m_layout.layoutName());
    }
    return uniqueName(kind, tr("Analysis"));
}

bool PresetsViewModel::rename(int kind, const QString &from, const QString &to)
{
    const auto name = to.trimmed();
    if (isBuiltIn(kind, from) || !nameProblem(kind, name, from).isEmpty()
            || !m_store.rename(kindKey(kind), from, name)) {
        return false;
    }
    if (kind == Io && m_settings.startupPreset() == from) {
        m_settings.setStartupPreset(name);
    }
    if (kind == Layout && m_layout.presetName() == from) {
        m_layout.setPresetName(name);
    }
    if (kind == Analysis && m_lastAnalysis == from) {
        m_lastAnalysis = name;
    }
    emit changed();
    return true;
}

QString PresetsViewModel::duplicate(int kind, const QString &name)
{
    auto values = kind == Analysis && isBuiltIn(kind, name) ? defaultAnalysis() : m_store.load(kindKey(kind), name);
    if (values.isEmpty()) {
        return {};
    }
    const auto copy = uniqueName(kind, tr("%1 copy").arg(name));
    if (!m_store.save(kindKey(kind), copy, values)) {
        return {};
    }
    emit changed();
    return copy;
}

bool PresetsViewModel::remove(int kind, const QString &name)
{
    if (isBuiltIn(kind, name) || !m_store.remove(kindKey(kind), name)) {
        return false;
    }
    if (kind == Io && m_settings.startupPreset() == name) {
        m_settings.setStartupPreset({});
    }
    if (kind == Layout && m_layout.presetName() == name) {
        m_layout.setPresetName({});
    }
    if (kind == Analysis && m_lastAnalysis == name) {
        m_lastAnalysis.clear();
    }
    emit changed();
    return true;
}

bool PresetsViewModel::importFile(const QUrl &file)
{
    const auto path = file.toLocalFile();
    const auto values = PresetStore::readFile(path);
    const auto kindName = values.value(QStringLiteral("kind")).toString();
    int kind = -1;
    for (int k : {Io, Layout, Analysis}) {
        if (kindKey(k) == kindName) {
            kind = k;
        }
    }
    const auto problem = kind < 0 ? QStringLiteral("not a preset") : check(kind, values);
    if (!problem.isEmpty()) {
        qWarning("%s: %s", qPrintable(path), qPrintable(problem));
        emit message(tr("%1 isn't a preset file, or it is damaged.").arg(QFileInfo(path).fileName()));
        return false;
    }
    const auto name = uniqueName(kind, values.value(QStringLiteral("name")).toString());
    if (!m_store.save(kindKey(kind), name, values)) {
        return false;
    }
    emit changed();
    emit imported(kind, name);
    return true;
}

bool PresetsViewModel::exportFile(int kind, const QString &name, const QUrl &file)
{
    auto values = kind == Analysis && isBuiltIn(kind, name) ? defaultAnalysis() : m_store.load(kindKey(kind), name);
    if (values.isEmpty()) {
        return false;
    }
    values[QStringLiteral("name")] = name;
    values[QStringLiteral("kind")] = kindKey(kind);
    return PresetStore::writeFile(file.toLocalFile(), values);
}

// --- I/O

bool PresetsViewModel::saveIo(const QString &name)
{
    const int row = liveRow();
    const auto *measurement = m_traces.measurement(row);
    if (!measurement || !nameProblem(Io, name).isEmpty()) {
        return false;
    }
    const auto device = measurement->deviceId();
    const bool rtaOnly = m_traces.isRtaOnly(row);
    const int inputs = static_cast<int>(m_inputs.inputChannels(device).size());
    // a channel past the last input is the generator's own signal
    const bool internal = !rtaOnly && static_cast<int>(measurement->referenceChanel()) >= inputs;
    QJsonArray outputs;
    for (int channel : m_generator.outputChannels()) {
        outputs.append(channel);
    }
    const auto output = m_generator.deviceId();
    const QJsonObject values{
        {"deviceId", device},
        {"deviceName", m_inputs.nameOf(device)},
        {"sampleRate", static_cast<int>(measurement->sampleRate())},
        {"measureOnly", rtaOnly},
        // empty: the test signal plays on the input's interface (Setup ②)
        {"outputDeviceId", output == device ? QString{} : output},
        {"micChannel", static_cast<int>(measurement->dataChanel())},
        {"referenceChannel", internal || rtaOnly ? std::min(1, std::max(0, inputs - 1))
                                                 : static_cast<int>(measurement->referenceChanel())},
        {"internalReference", internal},
        {"outputs", outputs},
        {"calibrationFile", m_traces.calibrationFile(row)},
        {"delay", measurement->delay()},
        {"gain", measurement->gain()},
        {"offset", measurement->offset()},
    };
    if (!m_store.save(kindKey(Io), name.trimmed(), values)) {
        return false;
    }
    emit changed();
    return true;
}

bool PresetsViewModel::loadIo(const QString &name)
{
    const auto values = loadable(Io, name);
    if (values.isEmpty()) {
        return false;
    }
    const auto device = values.value("deviceId").toString();
    const bool connected = !device.isEmpty() && m_inputs.indexOf(device) >= 0;
    if (connected && values.contains("sampleRate")) {
        m_audio.setSampleRate(device, static_cast<unsigned int>(values.value("sampleRate").toInt()));
    }
    const bool measureOnly = values.value("measureOnly").toBool();
    MeasurementConfig config;
    config.deviceId = connected ? device : QString{};
    config.micChannel = static_cast<unsigned int>(values.value("micChannel").toInt());
    config.referenceChannel = measureOnly                                  ? MeasurementConfig::NO_REFERENCE
                              : values.value("internalReference").toBool() ? MeasurementConfig::INTERNAL_REFERENCE
                                                                           : values.value("referenceChannel").toInt();
    config.delay = values.value("delay").toInt();
    const auto calibration = values.value("calibrationFile").toString();
    bool calibrationFailed = false;

    // what the preset sets that addMeasurement() doesn't
    auto finish = [&](Measurement &measurement) {
        if (const auto gain = levelOf(values, "gain")) {
            measurement.setGain(*gain);
        }
        if (const auto offset = levelOf(values, "offset")) {
            measurement.setOffset(*offset);
        }
        if (!calibration.isEmpty()) {
            if (measurement.loadCalibrationFile(QUrl::fromLocalFile(calibration))) {
                measurement.setCalibration(true);
                m_traces.setCalibrationFile(measurement.uuid(), calibration);
            } else {
                calibrationFailed = true;
            }
        }
    };

    const auto text = tr("Load I/O preset %1").arg(quoted(name));
    int row = selectedLiveRow();
    if (auto *measurement = m_traces.measurement(row)) {
        m_traces.recordEdit({measurement->uuid()}, text, {}, [&]() {
            if (connected) {
                measurement->setDeviceId(device);
            }
            measurement->setDataChanel(config.micChannel);
            const int inputs = static_cast<int>(m_inputs.inputChannels(measurement->deviceId()).size());
            measurement->setReferenceChanel(
                static_cast<unsigned int>(config.referenceChannel >= 0 ? config.referenceChannel : inputs));
            measurement->setDelay(config.delay);
            m_traces.setRtaOnly(row, measureOnly);
            finish(*measurement);
        });
    } else {
        row = m_traces.addMeasurement(config);
        auto *added = m_traces.measurement(row);
        if (!added) {
            return false;
        }
        finish(*added);
        m_traces.recordAdded(text, {added->uuid()});
    }
    if (connected && !measureOnly) {
        const auto output = values.value("outputDeviceId").toString();
        m_generator.setDeviceId(output.isEmpty() ? device : output);
        QList<int> channels;
        for (const auto &value : values.value("outputs").toArray()) {
            channels.append(value.toInt());
        }
        m_generator.setOutputChannels(channels);
    }
    m_traces.select(row);
    emit m_traces.edited();
    if (calibrationFailed) {
        emit message(tr("Couldn't load the calibration file %1.").arg(QFileInfo(calibration).fileName()));
    }
    if (!connected) {
        const auto deviceName = values.value("deviceName").toString();
        emit interfaceMissing(deviceName.isEmpty() ? device : deviceName);
    }
    return true;
}

// --- layout

bool PresetsViewModel::saveLayout(const QString &name, const QVariantMap &view)
{
    if (!nameProblem(Layout, name).isEmpty()) {
        return false;
    }
    const QJsonObject values{
        {"layout", m_layout.toJson()},
        {"view", QJsonObject::fromVariantMap(view)},
        {"splTiles", m_spl.tilesJson()},
    };
    if (!m_store.save(kindKey(Layout), name.trimmed(), values)) {
        return false;
    }
    m_layout.setPresetName(name.trimmed());
    emit changed();
    return true;
}

bool PresetsViewModel::loadLayout(const QString &name)
{
    const auto values = loadable(Layout, name);
    if (values.isEmpty()) {
        return false;
    }
    m_layout.fromJson(values.value("layout").toObject());
    if (values.value("splTiles").isArray()) {
        m_spl.setTilesJson(values.value("splTiles").toArray());
    }
    m_layout.setPresetName(name);
    emit viewStateRestored(values.value("view").toObject().toVariantMap());
    return true;
}

// --- analysis

bool PresetsViewModel::saveAnalysis(const QString &name)
{
    const auto *measurement = m_traces.measurement(selectedLiveRow());
    if (!measurement || !nameProblem(Analysis, name).isEmpty()) {
        return false;
    }
    if (!m_store.save(kindKey(Analysis), name.trimmed(), analysisOf(*measurement, m_layout.smoothing()))) {
        return false;
    }
    m_lastAnalysis = name.trimmed();
    emit changed();
    return true;
}

bool PresetsViewModel::loadAnalysis(const QString &name)
{
    const auto values = loadable(Analysis, name);
    auto *measurement = m_traces.measurement(selectedLiveRow());
    if (values.isEmpty() || !measurement) {
        return false;
    }
    m_lastAnalysis = name;
    m_traces.recordEdit({measurement->uuid()}, tr("Load analysis preset %1").arg(quoted(name)), {}, [&]() {
        applyAnalysis(*measurement, values);
    });
    // a view setting, which undo leaves (D69)
    if (values.value(SMOOTHING).isDouble()) {
        m_layout.setSmoothing(values.value(SMOOTHING).toInt());
    }
    emit m_traces.edited();
    return true;
}

void PresetsViewModel::applyAnalysisToAll()
{
    const int selected = selectedLiveRow();
    const auto *measurement = m_traces.measurement(selected);
    if (!measurement) {
        return;
    }
    const auto values = analysisOf(*measurement, m_layout.smoothing());
    QList<QUuid> others;
    for (int row = 0; row < m_traces.rowCount(); ++row) {
        if (row != selected && m_traces.kind(row) == TracesViewModel::Live && m_traces.measurement(row)) {
            others << m_traces.uuidAt(row);
        }
    }
    if (others.isEmpty()) {
        return;
    }
    m_traces.recordEdit(others, tr("Apply analysis settings to all live measurements"), {}, [&]() {
        for (const auto &uuid : std::as_const(others)) {
            if (auto *other = m_traces.measurement(m_traces.rowOf(uuid))) {
                applyAnalysis(*other, values);
            }
        }
    });
    emit m_traces.edited();
}

void PresetsViewModel::applyAnalysis(Measurement &measurement, const QJsonObject &values)
{
    // A key that isn't a number leaves the setting, as the engine's own
    // loader does. The type before its value.
    if (values.value(MODE).isDouble()) {
        measurement.setMode(static_cast<Meta::Measurement::Mode>(values.value(MODE).toInt()));
    }
    if (values.value(WINDOW).isDouble()) {
        measurement.setWindowFunctionType(static_cast<WindowFunction::Type>(values.value(WINDOW).toInt()));
    }
    if (values.value(AVERAGE_TYPE).isDouble()) {
        measurement.setAverageType(static_cast<Meta::Measurement::AverageType>(values.value(AVERAGE_TYPE).toInt()));
    }
    if (values.value(AVERAGE).isDouble()) {
        measurement.setAverage(static_cast<unsigned int>(values.value(AVERAGE).toInt()));
    }
    if (values.value(FILTERS_FREQUENCY).isDouble()) {
        measurement.setFiltersFrequency(static_cast<Filter::Frequency>(values.value(FILTERS_FREQUENCY).toInt()));
    }
    if (values.value(INPUT_FILTER).isDouble()) {
        measurement.setInputFilter(static_cast<Meta::Measurement::InputFilter>(values.value(INPUT_FILTER).toInt()));
    }
}

// --- values

QJsonObject PresetsViewModel::loadable(int kind, const QString &name)
{
    auto values = preset(kind, name);
    if (values.isEmpty() && exists(kind, name)) {
        emit message(tr("The preset %1 is damaged.").arg(name));
    }
    return values;
}

QJsonObject PresetsViewModel::preset(int kind, const QString &name) const
{
    const auto values = kind == Analysis && isBuiltIn(kind, name) ? defaultAnalysis()
                                                                  : m_store.load(kindKey(kind), name);
    if (values.isEmpty()) {
        return {};
    }
    const auto problem = check(kind, values);
    if (!problem.isEmpty()) {
        qWarning("%s preset %s: %s", qPrintable(kindKey(kind)), qPrintable(name), qPrintable(problem));
        return {};
    }
    return values;
}

QString PresetsViewModel::check(int kind, const QJsonObject &values) const
{
    switch (kind) {
    case Io: {
        for (const char *key : {"micChannel", "referenceChannel"}) {
            if (!intOrAbsent(values.value(key), 0, MAX_CHANNELS - 1)) {
                return QStringLiteral("%1 is out of range").arg(key);
            }
        }
        const auto outputs = values.value("outputs").toArray();
        for (const auto &channel : outputs) {
            if (!intOrAbsent(channel, 0, MAX_CHANNELS - 1)) {
                return QStringLiteral("outputs is out of range");
            }
        }
        if (!intOrAbsent(values.value("sampleRate"), 1, MAX_SAMPLE_RATE)) {
            return QStringLiteral("sampleRate is out of range");
        }
        if (!intOrAbsent(values.value("delay"), -MAX_DELAY, MAX_DELAY)) {
            return QStringLiteral("delay is out of range");
        }
        for (const char *key : {"gain", "offset"}) {
            if (values.contains(key) && !levelOf(values, key)) {
                return QStringLiteral("%1 is out of range").arg(key);
            }
        }
        return {};
    }
    case Layout: {
        const auto layout = values.value("layout").toObject();
        if (!intOrAbsent(layout.value("layout"), LayoutViewModel::TransferFunction, LayoutViewModel::Custom)) {
            return QStringLiteral("layout.layout is out of range");
        }
        if (!intOrAbsent(layout.value(SMOOTHING), 0, m_layout.smoothingNames().size() - 1)) {
            return QStringLiteral("layout.smoothing is out of range");
        }
        return {};
    }
    case Analysis: {
        const auto problem = OsmFile::checkMeasurement(values);
        if (!problem.isEmpty()) {
            return problem;
        }
        if (!intOrAbsent(values.value(AVERAGE), 1, MAX_FIFO)) {
            return QStringLiteral("average is out of range");
        }
        if (!intOrAbsent(values.value(SMOOTHING), 0, m_layout.smoothingNames().size() - 1)) {
            return QStringLiteral("smoothing is out of range");
        }
        return {};
    }
    }
    return QStringLiteral("unknown kind");
}

QJsonObject PresetsViewModel::analysisOf(const Measurement &measurement, int smoothing)
{
    return {
        {MODE, static_cast<int>(measurement.mode())},
        {WINDOW, static_cast<int>(measurement.windowFunctionType())},
        {AVERAGE_TYPE, static_cast<int>(measurement.averageType())},
        {AVERAGE, static_cast<int>(measurement.average())},
        {FILTERS_FREQUENCY, static_cast<int>(measurement.filtersFrequency())},
        {INPUT_FILTER, static_cast<int>(measurement.inputFilter())},
        {SMOOTHING, smoothing},
    };
}

QJsonObject PresetsViewModel::defaultAnalysis()
{
    return {
        {MODE, Meta::Measurement::FFT14},
        {WINDOW, WindowFunction::Hann},
        {AVERAGE_TYPE, Meta::Measurement::LPF},
        {AVERAGE, 1},
        {FILTERS_FREQUENCY, Filter::FourthHz},
        {INPUT_FILTER, Meta::Measurement::Z},
        {SMOOTHING, LayoutViewModel::DEFAULT_SMOOTHING},
    };
}

// The settings that change what is measured: the FIFO depth only with
// FIFO averaging, the low-pass frequency only with low-pass averaging.
bool PresetsViewModel::sameAnalysis(const QJsonObject &a, const QJsonObject &b)
{
    for (const auto &key : {MODE, WINDOW, AVERAGE_TYPE, INPUT_FILTER, SMOOTHING}) {
        if (a.value(key).toInt(-1) != b.value(key).toInt(-1)) {
            return false;
        }
    }
    const int type = a.value(AVERAGE_TYPE).toInt();
    if (type == Meta::Measurement::FIFO && a.value(AVERAGE).toInt(-1) != b.value(AVERAGE).toInt(-1)) {
        return false;
    }
    if (type == Meta::Measurement::LPF
            && a.value(FILTERS_FREQUENCY).toInt(-1) != b.value(FILTERS_FREQUENCY).toInt(-1)) {
        return false;
    }
    return true;
}

std::optional<float> PresetsViewModel::levelOf(const QJsonObject &preset, const char *key)
{
    const auto value = preset.value(QLatin1String(key));
    if (!value.isDouble()) {
        return std::nullopt;
    }
    const double dB = value.toDouble();
    if (!std::isfinite(dB) || std::fabs(dB) >= MAX_LEVEL) {
        return std::nullopt;
    }
    return static_cast<float>(dB);
}

// --- following the selection

int PresetsViewModel::selectedLiveRow() const
{
    const int row = m_traces.currentIndex();
    return m_traces.kind(row) == TracesViewModel::Live && m_traces.measurement(row) ? row : -1;
}

int PresetsViewModel::liveRow() const
{
    const int selected = selectedLiveRow();
    if (selected >= 0) {
        return selected;
    }
    for (int row = 0; row < m_traces.rowCount(); ++row) {
        if (m_traces.kind(row) == TracesViewModel::Live && m_traces.measurement(row)) {
            return row;
        }
    }
    return -1;
}

void PresetsViewModel::followSelection()
{
    auto *measurement = m_traces.measurement(selectedLiveRow());
    const QUuid uuid = measurement ? measurement->uuid() : QUuid{};
    if (uuid != m_followed) {
        for (const auto &connection : std::as_const(m_connections)) {
            disconnect(connection);
        }
        m_connections.clear();
        m_followed = uuid;
        if (measurement) {
            auto settingChanged = [this]() {
                emit currentAnalysisChanged();
            };
            m_connections << connect(measurement, &Measurement::modeChanged, this, settingChanged)
                          << connect(measurement, &Measurement::windowFunctionTypeChanged, this, settingChanged)
                          << connect(measurement, &Measurement::averageTypeChanged, this, settingChanged)
                          << connect(measurement, &Measurement::averageChanged, this, settingChanged)
                          << connect(measurement, &Measurement::filtersFrequencyChanged, this, settingChanged)
                          << connect(measurement, &Measurement::inputFilterChanged, this, settingChanged);
        }
    }
    emit currentAnalysisChanged();
}
