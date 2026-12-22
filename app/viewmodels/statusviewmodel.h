// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_STATUSVIEWMODEL_H
#define APP_STATUSVIEWMODEL_H

#include <QAbstractListModel>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include "platform/cpumeter.h"

namespace engine {
class InputMonitor;
}
class TracesViewModel;
class GeneratorViewModel;
class DeviceListViewModel;

// One peak meter per input that a live measurement uses (DESIGN.md §5.8).
class MeterListModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by a view model")

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool anyClipped READ anyClipped NOTIFY levelsChanged)
    // what a screen reader announces (§17.2): "Clipping: In 1, In 2"
    Q_PROPERTY(QString clippedText READ clippedText NOTIFY levelsChanged)

public:
    struct Meter {
        int channel = 0;
        QString name;      // the device's name for the input, if any
        double peak = -std::numeric_limits<double>::infinity();   // dBFS
        double slow = -std::numeric_limits<double>::infinity();   // dBFS, 1 s RMS
        bool clipped = false;
    };

    enum Role {
        ChannelRole = Qt::UserRole + 1,
        LabelRole,          // "In 1"
        NameRole,
        PeakRole,           // dBFS
        LevelTextRole,      // "−23", "CLIP", "−∞"
        FractionRole,       // 0-1 over the meter's range
        ClippedRole,
        AccessibleRole,     // "Input 1, −23 dBFS, clipping"
    };

    static constexpr double RANGE_DB = 60;   // the bar spans -60 to 0 dBFS

    explicit MeterListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setMeters(const QList<Meter> &meters);
    const QList<Meter> &meters() const;
    bool anyClipped() const;
    QString clippedText() const;
    Q_INVOKABLE int channelAt(int row) const;

    static QString label(int channel);   // "In 1"
    static double fraction(double peak);

signals:
    void countChanged();
    void levelsChanged();

private:
    QList<Meter> m_meters;
};

// The status bar (DESIGN.md §5.8): input meters, sample rate and buffer
// size, CPU use, the selected measurement's delay, and the test signal.
class StatusViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(MeterListModel *meters READ meters CONSTANT)
    Q_PROPERTY(QString formatText READ formatText NOTIFY formatChanged)
    Q_PROPERTY(QString cpuText READ cpuText NOTIFY cpuChanged)
    Q_PROPERTY(double cpu READ cpu NOTIFY cpuChanged)
    Q_PROPERTY(QString delayText READ delayText NOTIFY delayChanged)
    Q_PROPERTY(QString signalText READ signalText NOTIFY signalChanged)
    // the same for a screen reader (§17.2): "Test signal playing, Pink
    // noise, −20 dBFS", without the dot
    Q_PROPERTY(QString signalAccessibleText READ signalAccessibleText NOTIFY signalChanged)
    Q_PROPERTY(bool signalPlaying READ signalPlaying NOTIFY signalChanged)

public:
    static constexpr int METER_INTERVAL = 100;   // ms
    static constexpr int CPU_INTERVAL = 1000;    // ms, §5.8

    StatusViewModel(engine::InputMonitor &monitor, TracesViewModel &traces, GeneratorViewModel &generator,
                    DeviceListViewModel &inputs, QObject *parent = nullptr);

    MeterListModel *meters() const;
    QString formatText() const;
    QString cpuText() const;
    double cpu() const;
    QString delayText() const;
    QString signalText() const;
    QString signalAccessibleText() const;
    bool signalPlaying() const;

    // While the Setup assistant uses the input monitor for its own device.
    void setSuspended(bool suspended);
    bool suspended() const;

    Q_INVOKABLE void resetClip();
    Q_INVOKABLE void selectChannel(int channel);   // the measurement that uses it

    void refresh();   // the meters and the monitor's device; also every METER_INTERVAL

signals:
    void formatChanged();
    void cpuChanged();
    void delayChanged();
    void signalChanged();

private:
    void updateMonitor();
    void updateFormat();
    void sampleCpu();

    engine::InputMonitor &m_monitor;
    TracesViewModel &m_traces;
    GeneratorViewModel &m_generator;
    DeviceListViewModel &m_inputs;
    MeterListModel *m_meters;
    QTimer m_meterTimer;
    QTimer m_cpuTimer;
    CpuMeter m_cpuMeter;
    double m_cpu = 0;
    QString m_formatText;
    QString m_failedDevice;   // could not be opened; not retried until the device changes
    QList<int> m_latched;     // clipped inputs, when the measurements' meters stand in
    bool m_suspended = false;
};

#endif // APP_STATUSVIEWMODEL_H
