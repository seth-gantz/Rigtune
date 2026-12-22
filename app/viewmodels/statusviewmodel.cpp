// SPDX-License-Identifier: GPL-3.0-or-later
#include "statusviewmodel.h"

#include <algorithm>
#include <cmath>

#include "devicelistviewmodel.h"
#include "format.h"
#include "generatorviewmodel.h"
#include "monitor/inputmonitor.h"
#include "source/measurement.h"
#include "traceviewmodel.h"
#include "tracesviewmodel.h"

// --- MeterListModel

MeterListModel::MeterListModel(QObject *parent) : QAbstractListModel(parent) {}

int MeterListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_meters.size());
}

QVariant MeterListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_meters.size()) {
        return {};
    }
    const auto &meter = m_meters.at(index.row());
    switch (role) {
    case ChannelRole:
        return meter.channel;
    case Qt::DisplayRole:
    case LabelRole:
        return label(meter.channel);
    case NameRole:
        return meter.name;
    case PeakRole:
        return meter.peak;
    case LevelTextRole:
        if (meter.clipped) {
            return tr("CLIP");
        }
        return meter.peak > -150 ? Format::number(meter.peak, 0) : QStringLiteral("−∞");
    case FractionRole:
        return fraction(meter.peak);
    case ClippedRole:
        return meter.clipped;
    case AccessibleRole: {
        auto text = tr("Input %1, %2").arg(meter.channel + 1).arg(Format::dB(meter.peak));
        if (meter.clipped) {
            text += tr(", clipping");
        }
        return text;
    }
    default:
        return {};
    }
}

QHash<int, QByteArray> MeterListModel::roleNames() const
{
    return {
        {ChannelRole, "channel"},
        {LabelRole, "label"},
        {NameRole, "inputName"},
        {PeakRole, "peak"},
        {LevelTextRole, "levelText"},
        {FractionRole, "fraction"},
        {ClippedRole, "clipped"},
        {AccessibleRole, "accessibleText"},
    };
}

void MeterListModel::setMeters(const QList<Meter> &meters)
{
    const bool sameChannels = meters.size() == m_meters.size()
                              && std::equal(meters.cbegin(), meters.cend(), m_meters.cbegin(),
                                            [](const Meter &a, const Meter &b) {
                                                return a.channel == b.channel && a.name == b.name;
                                            });
    if (!sameChannels) {
        beginResetModel();
        m_meters = meters;
        endResetModel();
        emit countChanged();
    } else {
        m_meters = meters;
        if (!m_meters.isEmpty()) {
            emit dataChanged(index(0), index(static_cast<int>(m_meters.size()) - 1),
                             {PeakRole, LevelTextRole, FractionRole, ClippedRole, AccessibleRole});
        }
    }
    emit levelsChanged();
}

const QList<MeterListModel::Meter> &MeterListModel::meters() const
{
    return m_meters;
}

bool MeterListModel::anyClipped() const
{
    return std::any_of(m_meters.cbegin(), m_meters.cend(), [](const Meter &meter) {
        return meter.clipped;
    });
}

QString MeterListModel::clippedText() const
{
    QStringList inputs;
    for (const auto &meter : m_meters) {
        if (meter.clipped) {
            inputs << label(meter.channel);
        }
    }
    return inputs.isEmpty() ? QString() : tr("Clipping: %1").arg(inputs.join(QStringLiteral(", ")));
}

int MeterListModel::channelAt(int row) const
{
    return row >= 0 && row < m_meters.size() ? m_meters.at(row).channel : -1;
}

QString MeterListModel::label(int channel)
{
    return tr("In %1").arg(channel + 1);
}

double MeterListModel::fraction(double peak)
{
    if (std::isnan(peak)) {
        return 0;
    }
    return std::clamp((peak + RANGE_DB) / RANGE_DB, 0.0, 1.0);
}

// --- StatusViewModel

StatusViewModel::StatusViewModel(engine::InputMonitor &monitor, TracesViewModel &traces,
                                 GeneratorViewModel &generator, DeviceListViewModel &inputs, QObject *parent)
    : QObject(parent),
      m_monitor(monitor),
      m_traces(traces),
      m_generator(generator),
      m_inputs(inputs),
      m_meters(new MeterListModel(this))
{
    m_meterTimer.setInterval(METER_INTERVAL);
    connect(&m_meterTimer, &QTimer::timeout, this, &StatusViewModel::refresh);
    m_meterTimer.start();
    m_cpuTimer.setInterval(CPU_INTERVAL);
    connect(&m_cpuTimer, &QTimer::timeout, this, &StatusViewModel::sampleCpu);
    m_cpuTimer.start();

    connect(&m_monitor, &engine::InputMonitor::formatChanged, this, &StatusViewModel::updateFormat);
    connect(&m_monitor, &engine::InputMonitor::openChanged, this, &StatusViewModel::updateFormat);

    connect(&m_generator, &GeneratorViewModel::playingChanged, this, &StatusViewModel::signalChanged);
    connect(&m_generator, &GeneratorViewModel::typeChanged, this, &StatusViewModel::signalChanged);
    connect(&m_generator, &GeneratorViewModel::levelChanged, this, &StatusViewModel::signalChanged);

    auto *settings = m_traces.current()->measurement();
    connect(settings, &MeasurementSettingsViewModel::changed, this, &StatusViewModel::delayChanged);
    connect(m_traces.current(), &TraceViewModel::traceChanged, this, &StatusViewModel::delayChanged);
    // Queued: countChanged comes while the source list holds its lock, and
    // refresh() may open an audio device.
    connect(&m_traces, &TracesViewModel::countChanged, this, &StatusViewModel::refresh, Qt::QueuedConnection);
}

MeterListModel *StatusViewModel::meters() const
{
    return m_meters;
}

QString StatusViewModel::formatText() const
{
    return m_formatText;
}

QString StatusViewModel::cpuText() const
{
    return tr("CPU %1%").arg(Format::number(m_cpu, 0));
}

double StatusViewModel::cpu() const
{
    return m_cpu;
}

QString StatusViewModel::delayText() const
{
    const auto *settings = m_traces.current()->measurement();
    if (!settings->valid() || settings->rtaOnly()) {
        return {};
    }
    return tr("Delay %1").arg(settings->delayText());
}

QString StatusViewModel::signalText() const
{
    if (!m_generator.playing()) {
        return tr("Test signal off");
    }
    return QStringLiteral("● %1 %2").arg(m_generator.typeName(), m_generator.levelText());
}

QString StatusViewModel::signalAccessibleText() const
{
    if (!m_generator.playing()) {
        return tr("Test signal off");
    }
    return tr("Test signal playing, %1, %2").arg(m_generator.typeName(), m_generator.levelText());
}

bool StatusViewModel::signalPlaying() const
{
    return m_generator.playing();
}

void StatusViewModel::setSuspended(bool suspended)
{
    if (m_suspended == suspended) {
        return;
    }
    m_suspended = suspended;
    m_failedDevice.clear();
    refresh();
}

bool StatusViewModel::suspended() const
{
    return m_suspended;
}

void StatusViewModel::resetClip()
{
    m_monitor.resetClip();
    m_latched.clear();
    refresh();
}

void StatusViewModel::selectChannel(int channel)
{
    const auto device = m_traces.liveDevices().value(0);
    for (int row = 0; row < m_traces.rowCount(); ++row) {
        auto *measurement = m_traces.measurement(row);
        if (measurement && measurement->deviceId() == device
                && (static_cast<int>(measurement->dataChanel()) == channel
                    || (!m_traces.isRtaOnly(row) && static_cast<int>(measurement->referenceChanel()) == channel))) {
            m_traces.select(row);
            return;
        }
    }
}

void StatusViewModel::refresh()
{
    if (m_suspended) {
        return;
    }
    updateMonitor();
    const auto device = m_traces.liveDevices().value(0);
    const auto channels = device.isEmpty() ? QList<int>{} : m_traces.liveChannels(device);
    const auto names = m_inputs.inputChannels(device);
    const bool monitored = m_monitor.isOpen() && m_monitor.deviceId() == device;

    QList<MeterListModel::Meter> meters;
    meters.reserve(channels.size());
    for (int channel : channels) {
        MeterListModel::Meter meter;
        meter.channel = channel;
        meter.name = names.value(channel);
        if (monitored) {
            const auto level = m_monitor.level(static_cast<unsigned int>(channel));
            meter.peak = level.peak;
            meter.slow = level.slow;
            meter.clipped = level.clipped;
        } else {
            // The device could not be opened a second time: the
            // measurements' own meters stand in (D47).
            for (int row = 0; row < m_traces.rowCount(); ++row) {
                auto *measurement = m_traces.measurement(row);
                if (!measurement || measurement->deviceId() != device || !measurement->active()) {
                    continue;
                }
                if (static_cast<int>(measurement->dataChanel()) == channel) {
                    meter.peak = std::max(meter.peak, static_cast<double>(measurement->measurementPeak()));
                } else if (!m_traces.isRtaOnly(row) && static_cast<int>(measurement->referenceChanel()) == channel) {
                    meter.peak = std::max(meter.peak, static_cast<double>(measurement->referencePeak()));
                }
            }
            if (meter.peak >= engine::InputMonitor::DEFAULT_CLIP_LEVEL && !m_latched.contains(channel)) {
                m_latched.append(channel);
            }
            meter.clipped = m_latched.contains(channel);
        }
        meters.append(meter);
    }
    m_meters->setMeters(meters);
}

void StatusViewModel::updateMonitor()
{
    const auto device = m_traces.liveDevices().value(0);
    if (device.isEmpty()) {
        if (m_monitor.isOpen()) {
            m_monitor.close();
        }
        m_failedDevice.clear();
        return;
    }
    if ((m_monitor.isOpen() && m_monitor.deviceId() == device) || device == m_failedDevice) {
        return;
    }
    if (!m_monitor.open(device)) {
        m_failedDevice = device;
        updateFormat();
    }
}

void StatusViewModel::updateFormat()
{
    unsigned int rate = 0;
    unsigned int buffer = 0;
    if (m_monitor.isOpen()) {
        rate = m_monitor.format().sampleRate;
        buffer = m_monitor.bufferSize();
    }
    for (int row = 0; !rate && row < m_traces.rowCount(); ++row) {
        if (auto *measurement = m_traces.measurement(row)) {
            rate = measurement->sampleRate();
        }
    }
    QString text;
    if (rate) {
        text = Format::sampleRate(rate);
        if (buffer) {
            text += tr(" · %1 samples").arg(buffer);
        }
    }
    if (text != m_formatText) {
        m_formatText = text;
        emit formatChanged();
    }
}

void StatusViewModel::sampleCpu()
{
    m_cpu = m_cpuMeter.sample();
    emit cpuChanged();
    updateFormat();
}
