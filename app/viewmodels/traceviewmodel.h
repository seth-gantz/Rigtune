// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_TRACEVIEWMODEL_H
#define APP_TRACEVIEWMODEL_H

#include <functional>

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include "shared/source_shared.h"

class Measurement;
class Stored;
class TracesViewModel;
class AppearanceViewModel;
class DeviceListViewModel;
class MeasurementSettingsViewModel;
class SnapshotViewModel;

// A live measurement's settings, Basic and Advanced (§5.7), in the
// interface's words (§18.2). The display lists are the view model's (T3).
class MeasurementSettingsViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by TraceViewModel")

    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(QString deviceId READ deviceId WRITE setDeviceId NOTIFY changed)
    Q_PROPERTY(QStringList inputNames READ inputNames NOTIFY changed)
    Q_PROPERTY(int micChannel READ micChannel WRITE setMicChannel NOTIFY changed)
    // inputNames, then "No loopback cable (internal reference)", then
    // "None (RTA only)"
    Q_PROPERTY(QStringList referenceOptions READ referenceOptions NOTIFY changed)
    Q_PROPERTY(int referenceIndex READ referenceIndex WRITE setReferenceIndex NOTIFY changed)
    Q_PROPERTY(int resolution READ resolution WRITE setResolution NOTIFY changed)
    Q_PROPERTY(QString resolutionText READ resolutionText NOTIFY changed)
    Q_PROPERTY(QString customResolutionText READ customResolutionText NOTIFY changed)
    Q_PROPERTY(QStringList fftSizeNames READ fftSizeNames CONSTANT)
    Q_PROPERTY(int fftSizeIndex READ fftSizeIndex WRITE setFftSizeIndex NOTIFY changed)
    Q_PROPERTY(int averaging READ averaging WRITE setAveraging NOTIFY changed)
    Q_PROPERTY(QStringList averagingNames READ averagingNames CONSTANT)
    Q_PROPERTY(QString averagingTip READ averagingTip CONSTANT)
    Q_PROPERTY(int averagingType READ averagingType WRITE setAveragingType NOTIFY changed)
    Q_PROPERTY(QStringList averagingTypeNames READ averagingTypeNames CONSTANT)
    Q_PROPERTY(int lowPassIndex READ lowPassIndex WRITE setLowPassIndex NOTIFY changed)
    Q_PROPERTY(QStringList lowPassNames READ lowPassNames CONSTANT)
    Q_PROPERTY(int fifoDepth READ fifoDepth WRITE setFifoDepth NOTIFY changed)
    Q_PROPERTY(int window READ window WRITE setWindow NOTIFY changed)
    Q_PROPERTY(QStringList windowNames READ windowNames CONSTANT)
    Q_PROPERTY(int delaySamples READ delaySamples WRITE setDelaySamples NOTIFY changed)
    Q_PROPERTY(double delayMs READ delayMs NOTIFY changed)
    Q_PROPERTY(QString delayText READ delayText NOTIFY changed)
    Q_PROPERTY(bool polarity READ polarity WRITE setPolarity NOTIFY changed)
    Q_PROPERTY(double gain READ gain WRITE setGain NOTIFY changed)
    Q_PROPERTY(double offset READ offset WRITE setOffset NOTIFY changed)
    Q_PROPERTY(int inputFilter READ inputFilter WRITE setInputFilter NOTIFY changed)
    Q_PROPERTY(QStringList inputFilterNames READ inputFilterNames CONSTANT)
    Q_PROPERTY(bool rtaOnly READ rtaOnly NOTIFY changed)
    Q_PROPERTY(double micLevel READ micLevel NOTIFY levelsChanged)          // dBFS, Slow peak
    Q_PROPERTY(double referenceLevel READ referenceLevel NOTIFY levelsChanged)
    Q_PROPERTY(unsigned int sampleRate READ sampleRate NOTIFY changed)
    Q_PROPERTY(QString findDelayMessage READ findDelayMessage NOTIFY findDelayMessageChanged)
    Q_PROPERTY(bool calibrationLoaded READ calibrationLoaded NOTIFY changed)
    Q_PROPERTY(bool useCalibration READ useCalibration WRITE setUseCalibration NOTIFY changed)

public:
    MeasurementSettingsViewModel(TracesViewModel &traces, AppearanceViewModel &appearance,
                                 DeviceListViewModel &devices, QObject *parent = nullptr);

    void setMeasurement(int row, Measurement *measurement);
    bool valid() const;

    QString deviceId() const;
    void setDeviceId(const QString &id);
    QStringList inputNames() const;
    int micChannel() const;
    void setMicChannel(int channel);
    QStringList referenceOptions() const;
    int referenceIndex() const;
    void setReferenceIndex(int index);

    enum Resolution { Fast, Balanced, Detailed, CustomResolution };
    Q_ENUM(Resolution)
    int resolution() const;
    void setResolution(int resolution);
    QString resolutionText() const;
    QString customResolutionText() const;
    QStringList fftSizeNames() const;
    int fftSizeIndex() const;
    void setFftSizeIndex(int index);

    enum Averaging { AveragingOff, Short, Medium, Long, CustomAveraging };
    Q_ENUM(Averaging)
    int averaging() const;
    void setAveraging(int averaging);
    QStringList averagingNames() const;
    // DESIGN.md §5.4: seconds from a change until Short, Medium and Long
    // have settled to 1 % of it (D45's measure) at Balanced resolution:
    // the 341 ms window fills, then the low-pass filter settles (0.9 s,
    // 1.6 s and 2.7 s, at one step per transform). Rounded to whole seconds
    // for the tooltip; tst_viewmodels::averagingSettleTimes checks them
    // against the engine's filters.
    static constexpr int SETTLE_SECONDS[] = {0, 1, 2, 3};
    QString averagingTip() const;
    int averagingType() const;
    void setAveragingType(int type);
    QStringList averagingTypeNames() const;
    int lowPassIndex() const;
    void setLowPassIndex(int index);
    QStringList lowPassNames() const;
    int fifoDepth() const;
    void setFifoDepth(int depth);

    int window() const;
    void setWindow(int window);
    QStringList windowNames() const;

    int delaySamples() const;
    void setDelaySamples(int samples);
    double delayMs() const;
    QString delayText() const;
    bool polarity() const;
    void setPolarity(bool invert);
    double gain() const;
    void setGain(double dB);
    double offset() const;
    void setOffset(double dB);
    int inputFilter() const;
    void setInputFilter(int filter);
    QStringList inputFilterNames() const;
    bool rtaOnly() const;
    double micLevel() const;
    double referenceLevel() const;
    unsigned int sampleRate() const;
    QString findDelayMessage() const;
    bool calibrationLoaded() const;
    bool useCalibration() const;
    void setUseCalibration(bool use);

    Q_INVOKABLE void findDelay();
    Q_INVOKABLE void resetAverages();
    Q_INVOKABLE bool loadCalibration(const QUrl &file);

    static unsigned int fftSize(int modeIndex);   // 0 for the log time window
    // "16384-point FFT · 2.9 Hz bins · 341 ms window" (§5.4)
    static QString resolutionText(int modeIndex, unsigned int sampleRate);
    static int resolutionOf(int modeIndex);
    static int averagingOf(const Measurement &measurement);
    static QString averagingText(const Measurement &measurement);   // "Long", "Average of last 8"
    static QString windowName(int window);
    // A snapshot's "Measured with" block (§5.7): date and time,
    // resolution, window, averaging.
    static QString summary(const Measurement &measurement);

signals:
    void changed();
    void levelsChanged();
    void findDelayMessageChanged();

private:
    TracesViewModel &m_traces;
    AppearanceViewModel &m_appearance;
    DeviceListViewModel &m_devices;
    // one undo step (§14), named `text`; see TracesViewModel::recordEdit()
    void edit(const QString &text, const QString &mergeKey, const std::function<void()> &change);
    void setFindDelayMessage(const QString &message);
    unsigned int effectiveSampleRate() const;
    int inputCount() const;

    QPointer<Measurement> m_measurement;
    int m_row = -1;
    QList<QMetaObject::Connection> m_connections;
    QString m_findDelayMessage;
};

// A snapshot's settings (§5.7).
class SnapshotViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by TraceViewModel")

    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(QString notes READ notes WRITE setNotes NOTIFY changed)
    Q_PROPERTY(double gain READ gain WRITE setGain NOTIFY changed)
    Q_PROPERTY(double delayMs READ delayMs WRITE setDelayMs NOTIFY changed)
    Q_PROPERTY(QString delayText READ delayText NOTIFY changed)
    Q_PROPERTY(bool polarity READ polarity WRITE setPolarity NOTIFY changed)
    Q_PROPERTY(bool flipMagnitude READ flipMagnitude WRITE setFlipMagnitude NOTIFY changed)
    Q_PROPERTY(bool ignoreCoherence READ ignoreCoherence WRITE setIgnoreCoherence NOTIFY changed)
    Q_PROPERTY(QString measuredWith READ measuredWith NOTIFY changed)

public:
    SnapshotViewModel(TracesViewModel &traces, AppearanceViewModel &appearance, QObject *parent = nullptr);

    void setSnapshot(int row, Stored *stored);
    bool valid() const;
    QString notes() const;
    void setNotes(const QString &notes);
    double gain() const;
    void setGain(double dB);
    double delayMs() const;
    void setDelayMs(double ms);
    QString delayText() const;
    bool polarity() const;
    void setPolarity(bool invert);
    bool flipMagnitude() const;
    void setFlipMagnitude(bool flip);
    bool ignoreCoherence() const;
    void setIgnoreCoherence(bool ignore);
    QString measuredWith() const;

signals:
    void changed();

private:
    void edit(const QString &text, const QString &mergeKey, const std::function<void()> &change);

    TracesViewModel &m_traces;
    AppearanceViewModel &m_appearance;
    QPointer<Stored> m_stored;
    int m_row = -1;
    QList<QMetaObject::Connection> m_connections;
};

// The Inspector's subject: the current trace of the Traces panel
// (DESIGN.md §5.7). Its header, plus the settings of a live measurement
// or a snapshot; computed and v1.1 traces show only their header.
class TraceViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by TracesViewModel")

    Q_PROPERTY(bool valid READ valid NOTIFY traceChanged)
    Q_PROPERTY(int row READ row NOTIFY traceChanged)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
    Q_PROPERTY(QColor color READ color NOTIFY colorChanged)
    Q_PROPERTY(int kind READ kind NOTIFY traceChanged)
    Q_PROPERTY(QString kindLabel READ kindLabel NOTIFY traceChanged)
    Q_PROPERTY(bool editable READ editable NOTIFY traceChanged)
    Q_PROPERTY(QStringList inputs READ inputs NOTIFY traceChanged)   // an average's or difference's
    Q_PROPERTY(MeasurementSettingsViewModel *measurement READ measurement CONSTANT)
    Q_PROPERTY(SnapshotViewModel *snapshot READ snapshot CONSTANT)

public:
    TraceViewModel(TracesViewModel &traces, AppearanceViewModel &appearance, DeviceListViewModel &devices,
                   QObject *parent = nullptr);

    bool valid() const;
    int row() const;
    QString name() const;
    void setName(const QString &name);
    QColor color() const;
    int kind() const;
    QString kindLabel() const;
    bool editable() const;
    QStringList inputs() const;
    MeasurementSettingsViewModel *measurement() const;
    SnapshotViewModel *snapshot() const;

    // TracesViewModel calls this when the current row or its trace changes.
    void setTrace(int row);

signals:
    void traceChanged();
    void nameChanged();
    void colorChanged();

private:
    TracesViewModel &m_traces;
    Shared::Source m_source;
    int m_row = -1;
    QList<QMetaObject::Connection> m_connections;
    MeasurementSettingsViewModel *m_measurement;
    SnapshotViewModel *m_snapshot;
};

#endif // APP_TRACEVIEWMODEL_H
