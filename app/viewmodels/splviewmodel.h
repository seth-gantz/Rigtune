// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_SPLVIEWMODEL_H
#define APP_SPLVIEWMODEL_H

#include <memory>
#include <vector>

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QPointer>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include "analysis/levels.h"
#include "charttrace.h"
#include "shared/source_shared.h"

class Settings;
class TracesViewModel;

// The SPL panel (DESIGN.md §7) and Calibrate SPL (§16.2). The panel
// follows one live measurement: the current trace if it is one, else the
// first. Each tile is one of OSM's meters, with the values
// engine/analysis/levels gives (ARCHITECTURE T20); this class only picks
// the meter, keeps Leq and peak holds, and writes the number as OSM did,
// to 0.1 dB.
//
// Calibration is OSM's own: the measurement's gain is set so that its
// LA Slow level reads the calibrator's level, with 0 dBFS = 140 dB SPL
// before gain (Measurement::applyAutoGain()). A measurement whose gain is
// not 0 dB counts as calibrated, and reads in dB SPL; until then its
// levels read in dBFS (D68).
class SplViewModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(bool hasSource READ hasSource NOTIFY sourceChanged)
    Q_PROPERTY(QString title READ title NOTIFY sourceChanged)   // "SPL — Main L", or "SPL"
    Q_PROPERTY(bool calibrated READ calibrated NOTIFY calibratedChanged)
    Q_PROPERTY(int tileCount READ rowCount WRITE setTileCount NOTIFY tileCountChanged)
    // the followed measurement's trace, for the level strip
    Q_PROPERTY(QList<Charts::ChartTrace *> levelTraces READ levelTraces NOTIFY sourceChanged)
    Q_PROPERTY(QStringList quantityNames READ quantityNames CONSTANT)
    Q_PROPERTY(QStringList curveNames READ curveNames CONSTANT)
    Q_PROPERTY(QStringList timeNames READ timeNames CONSTANT)
    Q_PROPERTY(QList<int> leqMinutes READ leqMinutes CONSTANT)

    // Calibrate SPL (§16.2), while the dialog watches the reading
    Q_PROPERTY(QString calibrationTitle READ calibrationTitle NOTIFY sourceChanged)
    Q_PROPERTY(double calibratorLevel READ calibratorLevel WRITE setCalibratorLevel NOTIFY readingChanged)
    Q_PROPERTY(QString readingText READ readingText NOTIFY readingChanged)       // "−26.3 dBFS"
    Q_PROPERTY(double readingFraction READ readingFraction NOTIFY readingChanged) // the bar, −80 to 0 dBFS
    Q_PROPERTY(bool steady READ steady NOTIFY readingChanged)
    Q_PROPERTY(QString afterText READ afterText NOTIFY readingChanged)           // "0 dBFS = 120.3 dB SPL"

public:
    // OSM's meter types (§7). Clock is OSM's "Time".
    enum Quantity { Rms, Peak, Crest, Thdn, Leq, Gain, Delay, Clock };
    Q_ENUM(Quantity)
    enum Curve { CurveA, CurveB, CurveC, CurveZ };
    Q_ENUM(Curve)
    enum Time { Fast, Slow };
    Q_ENUM(Time)

    enum Role {
        TitleRole = Qt::UserRole + 1,
        ValueTextRole,    // "96.4", "0.8", "—" without a value
        UnitRole,         // "dB SPL", "dBFS", "dB", "%", "ms", ""
        OverLimitRole,
        QuantityRole,
        CurveRole,
        TimeRole,
        LeqMinutesRole,
        HoldRole,
        HoldAllowedRole,  // D25: RMS, Peak, Crest, Leq and Gain
        CurveAllowedRole,
        TimeAllowedRole,
        LimitOnRole,
        LimitRole,
        AccessibleRole    // "LAeq 10 min, 96.4 dB SPL, over limit"
    };

    struct Tile {
        Quantity quantity = Rms;
        Curve curve = CurveA;
        Time time = Fast;
        int leqMinutes = 10;
        bool hold = false;
        bool limitOn = false;
        double limit = 0;
    };

    static constexpr int MIN_TILES = 1;
    static constexpr int MAX_TILES = 8;
    static constexpr int UPDATE_MS = 125;       // eight readings a second
    // §16.2: steady within ±0.5 dB for 2 s
    static constexpr int STEADY_MS = 2000;
    static constexpr float STEADY_DB = 1.0f;    // the spread allowed, max − min
    // Below this a reading is silence, never steady: a stopped or silent
    // input reads about −3000 dBFS, and calibrating to it would set a gain
    // of thousands of dB. Format::dB writes it "−∞" (D68).
    static constexpr float NO_SIGNAL_DBFS = -150;

    SplViewModel(TracesViewModel &traces, Settings &settings, QObject *parent = nullptr);
    ~SplViewModel() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool hasSource() const;
    QString title() const;
    bool calibrated() const;
    void setTileCount(int count);
    QList<Charts::ChartTrace *> levelTraces() const;
    QStringList quantityNames() const;
    QStringList curveNames() const;
    QStringList timeNames() const;
    QList<int> leqMinutes() const;

    Tile tile(int index) const;
    // the tile's number as the engine gives it, with the hold applied;
    // NaN where it does not apply (Time, Delay without a measurement)
    float value(int index) const;
    static Analysis::LevelSelection selection(const Tile &tile, bool calibrated);
    static QString titleOf(const Tile &tile);
    static QString valueText(const Tile &tile, float value);   // as OSM wrote it
    static QString unitOf(const Tile &tile, bool calibrated);

    Q_INVOKABLE void setTile(int index, int quantity, int curve, int time, int leqMinutes, bool hold);
    Q_INVOKABLE void setLimit(int index, bool on, double limit);
    // The tiles as layout presets keep them (§13); setting them checks
    // each value as the settings' copy is checked, and keeps them there.
    QJsonArray tilesJson() const;
    void setTilesJson(const QJsonArray &tiles);
    // §7: clears Leq and peak holds (R does too)
    Q_INVOKABLE void reset();
    // Reads the meters now; the timer does it every UPDATE_MS.
    Q_INVOKABLE void update();
    // Leq: one more second of the source's Fast level, while it measures;
    // the timer does it every second.
    void addSecond();

    // Follows `source` instead of the traces: for tests, without a window.
    void setSource(const Shared::Source &source);
    Shared::Source source() const;

    // --- Calibrate SPL
    QString calibrationTitle() const;
    double calibratorLevel() const;
    void setCalibratorLevel(double dB);
    QString readingText() const;
    double readingFraction() const;
    bool steady() const;
    QString afterText() const;
    // The dialog opened: watch the reading, starting the measurement if
    // it is stopped.
    Q_INVOKABLE void startCalibration();
    Q_INVOKABLE void stopCalibration();
    // One undoable step, "Calibrate SPL of 'Main L'"; false without a
    // steady reading.
    Q_INVOKABLE bool calibrate();
    // A reading at `ms`: the calibration timer adds the LA Slow level;
    // tests add their own.
    void addReading(float dBFS, qint64 ms);

signals:
    void sourceChanged();
    void calibratedChanged();
    void tileCountChanged();
    void readingChanged();

private:
    struct TileState {
        Tile tile;
        std::unique_ptr<Analysis::LeqMeter> leq;   // not movable: on the heap
        Analysis::PeakHold hold;
        float value = std::numeric_limits<float>::quiet_NaN();
    };

    void follow();
    void setFollowed(const Shared::Source &source);
    void configure(TileState &state);
    float read(const TileState &state) const;
    void save() const;
    void load();
    void fill(const QJsonArray &tiles);
    void gainChanged();
    void updateCalibrated();
    void readCalibration();

    TracesViewModel &m_traces;
    Settings &m_settings;
    std::vector<TileState> m_tiles;
    Shared::Source m_source;
    bool m_followTraces = true;
    bool m_calibrated = false;
    QList<QMetaObject::Connection> m_sourceConnections;
    QTimer m_updateTimer;
    QTimer m_secondTimer;

    // calibration
    QTimer m_readingTimer;
    QElapsedTimer m_clock;
    struct Reading {
        float dBFS;
        qint64 ms;
    };
    std::vector<Reading> m_readings;
    double m_calibratorLevel = 94;
};

#endif // APP_SPLVIEWMODEL_H
