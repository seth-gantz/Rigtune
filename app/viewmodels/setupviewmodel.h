// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_SETUPVIEWMODEL_H
#define APP_SETUPVIEWMODEL_H

#include <optional>

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "charttrace.h"
#include "setupthresholds.h"
#include "statusviewmodel.h"

namespace audio {
class Client;
}
namespace engine {
class InputMonitor;
}
class AppearanceViewModel;
class DeviceListViewModel;
class GeneratorViewModel;
class LayoutViewModel;
class PresetStore;
class Settings;
class TracesViewModel;

// The Setup assistant (DESIGN.md §6). Steps: 0 what to do (first launch
// only), 1 interface, 2 channels, 3 level, 4 delay, 5 save. "Measure only"
// leaves out step 4, the reference and the test signal.
//
// Choices take effect as each step is completed (§6): leaving step 2
// creates or updates the measurement and the test signal's outputs, step 4
// applies the delay, Finish saves the I/O preset and starts measuring.
// The test signal plays only in steps 3 and 4.
class SetupViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(bool open READ isOpen NOTIFY openChanged)
    Q_PROPERTY(int step READ step NOTIFY stepChanged)
    Q_PROPERTY(bool firstRun READ firstRun NOTIFY openChanged)
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(QStringList stepNames READ stepNames NOTIFY modeChanged)   // the step bar, ① on
    Q_PROPERTY(QList<int> stepNumbers READ stepNumbers NOTIFY modeChanged)
    Q_PROPERTY(int visitedStep READ visitedStep NOTIFY stepChanged)       // the bar is clickable up to here
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY stateChanged)
    Q_PROPERTY(bool canGoNext READ canGoNext NOTIFY stateChanged)
    Q_PROPERTY(bool canSkip READ canSkip NOTIFY stateChanged)
    Q_PROPERTY(QString nextText READ nextText NOTIFY stepChanged)

    // ① interface
    Q_PROPERTY(DeviceListViewModel *inputDevices READ inputDevices CONSTANT)
    Q_PROPERTY(DeviceListViewModel *outputDevices READ outputDevices CONSTANT)
    Q_PROPERTY(bool searching READ searching NOTIFY deviceChanged)   // "Looking for audio interfaces…"
    Q_PROPERTY(QString deviceId READ deviceId WRITE setDeviceId NOTIFY deviceChanged)
    // Driver (§6.1): the backends that list inputs, shown when there are
    // two or more (WASAPI and ASIO on Windows); the Interface list then
    // holds the chosen backend's devices. driverNames writes "ASIO®", and
    // asioLogo puts the ASIO Compatible logo beside the choice in builds
    // with ASIO (ARCHITECTURE.md §8, D80).
    Q_PROPERTY(QStringList drivers READ drivers NOTIFY deviceChanged)
    Q_PROPERTY(QStringList driverNames READ driverNames NOTIFY deviceChanged)
    Q_PROPERTY(QString driver READ driver WRITE setDriver NOTIFY deviceChanged)
    Q_PROPERTY(QVariantList driverDevices READ driverDevices NOTIFY deviceChanged)   // [{deviceId, name}]
    Q_PROPERTY(bool asioLogo READ asioLogo NOTIFY deviceChanged)
    Q_PROPERTY(QString deviceSummary READ deviceSummary NOTIFY deviceChanged)
    Q_PROPERTY(QString outputDeviceId READ outputDeviceId WRITE setOutputDeviceId NOTIFY deviceChanged)   // empty: same interface
    Q_PROPERTY(QVariantList sampleRates READ sampleRates NOTIFY deviceChanged)   // [{rate, text}]
    Q_PROPERTY(int sampleRate READ sampleRate WRITE setSampleRate NOTIFY deviceChanged)
    Q_PROPERTY(bool canSetSampleRate READ canSetSampleRate NOTIFY deviceChanged)
    Q_PROPERTY(QString bufferText READ bufferText NOTIFY formatChanged)
    Q_PROPERTY(QStringList presetNames READ presetNames NOTIFY presetsChanged)

    // ② channels
    Q_PROPERTY(QStringList inputNames READ inputNames NOTIFY deviceChanged)
    Q_PROPERTY(QStringList outputNames READ outputNames NOTIFY deviceChanged)
    Q_PROPERTY(int micChannel READ micChannel WRITE setMicChannel NOTIFY channelsChanged)
    Q_PROPERTY(int referenceChannel READ referenceChannel WRITE setReferenceChannel NOTIFY channelsChanged)
    Q_PROPERTY(bool internalReference READ internalReference WRITE setInternalReference NOTIFY channelsChanged)
    Q_PROPERTY(QVariantList outputs READ outputs WRITE setOutputs NOTIFY channelsChanged)
    Q_PROPERTY(QString channelsError READ channelsError NOTIFY channelsChanged)
    Q_PROPERTY(QString calibrationFile READ calibrationFile NOTIFY channelsChanged)
    Q_PROPERTY(MeterListModel *meters READ meters CONSTANT)

    // ③ level
    Q_PROPERTY(bool listening READ listening NOTIFY levelChanged)
    Q_PROPERTY(QString roomNoiseText READ roomNoiseText NOTIFY levelChanged)
    Q_PROPERTY(double micPeak READ micPeak NOTIFY levelChanged)
    Q_PROPERTY(double referencePeak READ referencePeak NOTIFY levelChanged)
    Q_PROPERTY(QString micLevelText READ micLevelText NOTIFY levelChanged)
    Q_PROPERTY(QString referenceLevelText READ referenceLevelText NOTIFY levelChanged)
    Q_PROPERTY(int micStatus READ micStatus NOTIFY levelChanged)          // Status, or -1 before a verdict
    Q_PROPERTY(QString micMessage READ micMessage NOTIFY levelChanged)
    Q_PROPERTY(int referenceStatus READ referenceStatus NOTIFY levelChanged)
    Q_PROPERTY(QString referenceMessage READ referenceMessage NOTIFY levelChanged)
    Q_PROPERTY(GeneratorViewModel *generator READ generator CONSTANT)

    // ④ delay
    Q_PROPERTY(bool finding READ finding NOTIFY delayChanged)
    Q_PROPERTY(bool clearPeak READ clearPeak NOTIFY delayChanged)
    Q_PROPERTY(int delaySamples READ delaySamples NOTIFY delayChanged)
    Q_PROPERTY(QString delayText READ delayText NOTIFY delayChanged)
    Q_PROPERTY(QString distanceText READ distanceText NOTIFY delayChanged)
    Q_PROPERTY(QString delayMessage READ delayMessage NOTIFY delayChanged)
    Q_PROPERTY(Charts::ChartTrace *impulseTrace READ impulseTrace NOTIFY delayChanged)

    // ⑤ save
    Q_PROPERTY(QString presetName READ presetName WRITE setPresetName NOTIFY saveChanged)
    Q_PROPERTY(bool useAtStart READ useAtStart WRITE setUseAtStart NOTIFY saveChanged)

public:
    enum Mode { TuneSystem, MeasureOnly };
    Q_ENUM(Mode)
    enum Status { Good = static_cast<int>(SetupThresholds::Status::Good),
                  Warning = static_cast<int>(SetupThresholds::Status::Warning),
                  Error = static_cast<int>(SetupThresholds::Status::Error) };
    Q_ENUM(Status)

    static constexpr int LEVEL_INTERVAL = 100;      // ms, meters and verdicts
    static constexpr double START_LEVEL = -40;      // dBFS, the fade's end (§6.3)
    // The delay finder transforms every 25 measurement ticks of 80 ms; its
    // first estimate is ready after 2 s.
    static constexpr int DELAY_START = 2500;        // ms

    SetupViewModel(audio::Client &client, engine::InputMonitor &monitor, TracesViewModel &traces,
                   GeneratorViewModel &generator, DeviceListViewModel &inputs, DeviceListViewModel &outputs,
                   LayoutViewModel &layout, AppearanceViewModel &appearance, Settings &settings,
                   PresetStore &presets, QObject *parent = nullptr);
    ~SetupViewModel() override;

    bool isOpen() const;
    int step() const;
    bool firstRun() const;
    int mode() const;
    void setMode(int mode);
    QStringList stepNames() const;
    QList<int> stepNumbers() const;
    int visitedStep() const;
    bool canGoBack() const;
    bool canGoNext() const;
    bool canSkip() const;
    QString nextText() const;

    DeviceListViewModel *inputDevices() const;
    DeviceListViewModel *outputDevices() const;
    bool searching() const;
    QString deviceId() const;
    void setDeviceId(const QString &id);
    QString deviceSummary() const;
    QStringList drivers() const;
    QStringList driverNames() const;
    QString driver() const;
    void setDriver(const QString &driver);
    QVariantList driverDevices() const;
    bool asioLogo() const;
    QString outputDeviceId() const;
    void setOutputDeviceId(const QString &id);
    QVariantList sampleRates() const;
    int sampleRate() const;
    void setSampleRate(int rate);
    bool canSetSampleRate() const;
    QString bufferText() const;
    QStringList presetNames() const;

    QStringList inputNames() const;
    QStringList outputNames() const;
    int micChannel() const;
    void setMicChannel(int channel);
    int referenceChannel() const;
    void setReferenceChannel(int channel);
    bool internalReference() const;
    void setInternalReference(bool internal);
    QVariantList outputs() const;
    void setOutputs(const QVariantList &outputs);
    QString channelsError() const;
    QString calibrationFile() const;
    MeterListModel *meters() const;

    bool listening() const;
    QString roomNoiseText() const;
    double roomNoise() const;
    double micPeak() const;
    double referencePeak() const;
    QString micLevelText() const;
    QString referenceLevelText() const;
    int micStatus() const;
    QString micMessage() const;
    int referenceStatus() const;
    QString referenceMessage() const;
    GeneratorViewModel *generator() const;

    bool finding() const;
    bool clearPeak() const;
    int delaySamples() const;
    QString delayText() const;
    QString distanceText() const;
    QString delayMessage() const;
    Charts::ChartTrace *impulseTrace() const;

    QString presetName() const;
    void setPresetName(const QString &name);
    bool useAtStart() const;
    void setUseAtStart(bool use);

    Q_INVOKABLE void start(bool firstRun = false);
    Q_INVOKABLE void next();
    Q_INVOKABLE void back();
    Q_INVOKABLE void skip();
    Q_INVOKABLE void goToStep(int step);   // a visited step, from the step bar
    Q_INVOKABLE void close();              // ✕ or Esc, after "Leave setup?"
    Q_INVOKABLE void findAgain();
    Q_INVOKABLE void applyPreset(const QString &name);
    Q_INVOKABLE bool setCalibrationFile(const QUrl &file);

    QUuid measurementUuid() const;   // the measurement Setup made or updated
    QJsonObject preset() const;      // the I/O preset of the current choices

signals:
    void openChanged();
    void stepChanged();
    void modeChanged();
    void stateChanged();
    void deviceChanged();
    void formatChanged();
    void presetsChanged();
    void channelsChanged();
    void levelChanged();
    void delayChanged();
    void saveChanged();
    void finished();

private:
    void enterStep(int step);
    void leaveStep(int step, bool forward);
    int nextStep(int from) const;
    int previousStep(int from) const;
    void chooseDefaultDevice();
    void openMonitor();
    void applyChannels();      // leaving step 2
    void startRoomNoise();
    void updateLevels();
    void startDelay();
    void finishSetup();
    void resetAveragesWhenSteady();
    void resetChannels();
    int measurementRow() const;

    audio::Client &m_client;
    engine::InputMonitor &m_monitor;
    TracesViewModel &m_traces;
    GeneratorViewModel &m_generator;
    DeviceListViewModel &m_inputs;
    DeviceListViewModel &m_outputs;
    LayoutViewModel &m_layout;
    AppearanceViewModel &m_appearance;
    Settings &m_settings;
    PresetStore &m_presets;

    MeterListModel *m_meters;
    QTimer m_levelTimer;
    QTimer m_roomTimer;
    QTimer m_delayTimer;
    QPointer<Charts::ChartTrace> m_impulse;

    bool m_open = false;
    bool m_firstRun = false;
    int m_step = 1;
    int m_visited = 1;
    int m_mode = TuneSystem;

    QString m_deviceId;
    QString m_driver;       // the Driver choice; the device's own backend wins
    QString m_outputDeviceId;
    int m_micChannel = 0;
    int m_referenceChannel = 1;
    bool m_internalReference = false;
    QList<bool> m_outputChannels;   // ticked test-signal outputs
    QString m_calibrationFile;
    // a preset's SPL calibration and reference gain, for the measurement (§13)
    std::optional<float> m_presetGain;
    std::optional<float> m_presetOffset;

    bool m_listening = false;
    double m_roomNoise;
    SetupThresholds::Verdict m_micVerdict;
    SetupThresholds::Verdict m_referenceVerdict;
    bool m_verdicts = false;

    QUuid m_measurement;
    bool m_finding = false;
    bool m_clearPeak = false;
    QString m_delayMessage;

    QString m_presetName;
    bool m_presetNameChosen = false;   // typed, or a preset's: keep it
    bool m_useAtStart = true;
    bool m_resumeSignal = false;       // playing as step 4 was left (§6.5, D49)
    QMetaObject::Connection m_steady;  // resetAveragesWhenSteady() waiting for the fade
};

#endif // APP_SETUPVIEWMODEL_H
