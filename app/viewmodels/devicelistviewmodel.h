// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_DEVICELISTVIEWMODEL_H
#define APP_DEVICELISTVIEWMODEL_H

#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>

#include "audio/deviceinfo.h"

namespace audio {
class Client;
}

// The audio interfaces with inputs, or with outputs (ARCHITECTURE T8),
// for Setup step ① and the Inspector. Follows the client's device list as
// devices come and go (DESIGN.md §6.1).
class DeviceListViewModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    // the audio backends of the listed devices, for Preferences (§16.3)
    Q_PROPERTY(QStringList drivers READ drivers NOTIFY devicesChanged)

public:
    enum Direction { Inputs, Outputs };
    Q_ENUM(Direction)

    enum Role {
        IdRole = Qt::UserRole + 1,
        NameRole,
        DriverRole,
        InputCountRole,
        OutputCountRole,
        SummaryRole,     // "2 inputs · 2 outputs"
    };

    DeviceListViewModel(audio::Client &client, Direction direction, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;
    QStringList drivers() const;

    Q_INVOKABLE int indexOf(const QString &id) const;
    Q_INVOKABLE QString idAt(int row) const;
    Q_INVOKABLE QString nameOf(const QString &id) const;
    Q_INVOKABLE QStringList inputChannels(const QString &id) const;
    Q_INVOKABLE QStringList outputChannels(const QString &id) const;

    audio::DeviceInfo info(const QString &id) const;
    static QString summary(const audio::DeviceInfo &info);

signals:
    void countChanged();
    void devicesChanged();

private:
    void refresh();

    audio::Client &m_client;
    Direction m_direction;
    audio::DeviceInfo::List m_devices;
};

#endif // APP_DEVICELISTVIEWMODEL_H
