// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodels/devicelistviewmodel.h"

#include "audio/client.h"

DeviceListViewModel::DeviceListViewModel(audio::Client &client, Direction direction, QObject *parent) :
    QAbstractListModel(parent), m_client(client), m_direction(direction)
{
    connect(&m_client, &audio::Client::deviceListChanged, this, &DeviceListViewModel::refresh);
    refresh();
}

void DeviceListViewModel::refresh()
{
    audio::DeviceInfo::List devices;
    for (const auto &info : m_client.getDeviceList()) {
        const bool wanted = m_direction == Inputs ? !info.inputChannels().isEmpty()
                                                  : !info.outputChannels().isEmpty();
        if (wanted) {
            devices.push_back(info);
        }
    }
    const bool countChanges = devices.size() != m_devices.size();
    beginResetModel();
    m_devices = devices;
    endResetModel();
    if (countChanges) {
        emit countChanged();
    }
    emit devicesChanged();
}

int DeviceListViewModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_devices.size());
}

QString DeviceListViewModel::summary(const audio::DeviceInfo &info)
{
    const auto inputs = info.inputChannels().size();
    const auto outputs = info.outputChannels().size();
    // English plurals written out: "%n input(s)" needs a translation file
    // to read "inputs", and the app loads none (D80)
    const QString in = inputs == 1 ? tr("1 input") : tr("%1 inputs").arg(inputs);
    const QString out = outputs == 1 ? tr("1 output") : tr("%1 outputs").arg(outputs);
    return in + QStringLiteral(" · ") + out;
}

QVariant DeviceListViewModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_devices.size()) {
        return {};
    }
    const auto &info = m_devices.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case NameRole:
        return info.name();
    case IdRole:
        return info.id();
    case DriverRole:
        return info.pluginName();
    case InputCountRole:
        return static_cast<int>(info.inputChannels().size());
    case OutputCountRole:
        return static_cast<int>(info.outputChannels().size());
    case SummaryRole:
        return summary(info);
    }
    return {};
}

QHash<int, QByteArray> DeviceListViewModel::roleNames() const
{
    return {
        {NameRole, "name"},
        {IdRole, "deviceId"},
        {DriverRole, "driver"},
        {InputCountRole, "inputCount"},
        {OutputCountRole, "outputCount"},
        {SummaryRole, "summary"},
    };
}

QStringList DeviceListViewModel::drivers() const
{
    QStringList list;
    for (const auto &info : m_devices) {
        if (!list.contains(info.pluginName())) {
            list << info.pluginName();
        }
    }
    return list;
}

int DeviceListViewModel::indexOf(const QString &id) const
{
    for (int i = 0; i < m_devices.size(); ++i) {
        if (m_devices.at(i).id() == id) {
            return i;
        }
    }
    return -1;
}

QString DeviceListViewModel::idAt(int row) const
{
    return row >= 0 && row < m_devices.size() ? m_devices.at(row).id() : QString();
}

audio::DeviceInfo DeviceListViewModel::info(const QString &id) const
{
    for (const auto &info : m_devices) {
        if (info.id() == id) {
            return info;
        }
    }
    return {};
}

QString DeviceListViewModel::nameOf(const QString &id) const
{
    return info(id).name();
}

QStringList DeviceListViewModel::inputChannels(const QString &id) const
{
    return info(id).inputChannels();
}

QStringList DeviceListViewModel::outputChannels(const QString &id) const
{
    return info(id).outputChannels();
}
