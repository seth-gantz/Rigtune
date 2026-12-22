// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_GENERATORVIEWMODEL_H
#define APP_GENERATORVIEWMODEL_H

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Generator;
class Settings;
class DeviceListViewModel;

// The test signal (DESIGN.md §5.1, "Test signal" in §18.2). Plays with the
// stepped fade-in of D2: from -60 dBFS to the set level, 1 dB every 50 ms,
// by stepping the engine generator's gain; Stop is immediate.
//
// The level is the engine's gain in dB, a ceiling for the peak: sine,
// sweep, white noise and burst peak at it; pink noise peaks about 4 dB
// and averages about 16 dB below it (D43).
class GeneratorViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(bool fading READ fading NOTIFY fadingChanged)
    Q_PROPERTY(int type READ type WRITE setType NOTIFY typeChanged)
    Q_PROPERTY(QStringList typeNames READ typeNames CONSTANT)
    Q_PROPERTY(int moreTypesFrom READ moreTypesFrom CONSTANT)
    Q_PROPERTY(QString typeName READ typeName NOTIFY typeChanged)
    Q_PROPERTY(QString playingText READ playingText NOTIFY typeChanged)
    Q_PROPERTY(double level READ level WRITE setLevel NOTIFY levelChanged)
    Q_PROPERTY(QString levelText READ levelText NOTIFY levelChanged)
    Q_PROPERTY(double gain READ gain NOTIFY gainChanged)   // the level now, during the fade
    Q_PROPERTY(int frequency READ frequency WRITE setFrequency NOTIFY settingsChanged)
    Q_PROPERTY(int startFrequency READ startFrequency WRITE setStartFrequency NOTIFY settingsChanged)
    Q_PROPERTY(int endFrequency READ endFrequency WRITE setEndFrequency NOTIFY settingsChanged)
    Q_PROPERTY(double duration READ duration WRITE setDuration NOTIFY settingsChanged)
    Q_PROPERTY(bool evenPolarity READ evenPolarity WRITE setEvenPolarity NOTIFY settingsChanged)
    Q_PROPERTY(QString deviceId READ deviceId WRITE setDeviceId NOTIFY deviceChanged)
    Q_PROPERTY(QStringList outputNames READ outputNames NOTIFY deviceChanged)
    Q_PROPERTY(QVariantList outputs READ outputs WRITE setOutputs NOTIFY outputsChanged)
    Q_PROPERTY(bool hasFrequency READ hasFrequency NOTIFY typeChanged)
    Q_PROPERTY(bool hasSweep READ hasSweep NOTIFY typeChanged)

public:
    static constexpr double MIN_LEVEL = -60;
    static constexpr double MAX_LEVEL = 0;
    static constexpr double FADE_STEP = 1;     // dB
    static constexpr int FADE_INTERVAL = 50;   // ms

    GeneratorViewModel(Generator &generator, Settings &settings, DeviceListViewModel &outputs,
                       QObject *parent = nullptr);

    bool playing() const;
    bool fading() const;

    int type() const;
    void setType(int type);
    QStringList typeNames() const;
    int moreTypesFrom() const;
    QString typeName() const;
    QString playingText() const;
    static int engineType(int type);

    double level() const;
    void setLevel(double dBFS);
    QString levelText() const;
    double gain() const;

    int frequency() const;
    void setFrequency(int hertz);
    int startFrequency() const;
    void setStartFrequency(int hertz);
    int endFrequency() const;
    void setEndFrequency(int hertz);
    double duration() const;
    void setDuration(double seconds);
    bool evenPolarity() const;
    void setEvenPolarity(bool even);
    bool hasFrequency() const;
    bool hasSweep() const;

    QString deviceId() const;
    void setDeviceId(const QString &id);
    QStringList outputNames() const;
    QVariantList outputs() const;            // one bool per output channel
    void setOutputs(const QVariantList &outputs);
    QList<int> outputChannels() const;
    void setOutputChannels(const QList<int> &channels);

    Q_INVOKABLE void play();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle();
    Q_INVOKABLE void louder(double dB = 3);
    Q_INVOKABLE void quieter(double dB = 3);
    // The sine an octave up or down, as OSM's buttons: within 1 Hz to
    // 24 kHz, the popover's range (PARITY.md §4)
    Q_INVOKABLE bool octaveUp();
    Q_INVOKABLE bool octaveDown();
    enum FrequencyLimits { MinFrequency = 1, MaxFrequency = 24000 };
    Q_ENUM(FrequencyLimits)

signals:
    void playingChanged();
    void fadingChanged();
    // Play's fade-in has ended with the signal playing at its level, or
    // at a lower one set during the fade. Not after Stop, nor after a
    // level change while playing, which takes effect at once (D63).
    void fadeInFinished();
    void typeChanged();
    void levelChanged();
    void gainChanged();
    void settingsChanged();
    void deviceChanged();
    void outputsChanged();

private:
    void step();
    void applyGain(double dB);

    Generator &m_generator;
    Settings &m_settings;
    DeviceListViewModel &m_devices;
    QTimer m_fade;
    int m_type = 0;
    double m_level;
    double m_gain;
    bool m_playing = false;
    // What was last asked for. The engine applies these settings on its
    // own thread a moment later, so reading them back at once would show,
    // and step from, the old ones. Nothing else sets them.
    int m_frequency;
    int m_startFrequency;
    int m_endFrequency;
    double m_duration;
    bool m_evenPolarity;
};

#endif // APP_GENERATORVIEWMODEL_H
