// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodels/splviewmodel.h"

#include <algorithm>
#include <cmath>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTime>

#include "persistence/settings.h"
#include "source/measurement.h"
#include "viewmodels/format.h"
#include "viewmodels/tracesviewmodel.h"

namespace {

const QList<int> LEQ_MINUTES{1, 5, 10, 15, 30, 60, 120};

Weighting::Curve engineCurve(SplViewModel::Curve curve)
{
    switch (curve) {
    case SplViewModel::CurveA:
        return Weighting::A;
    case SplViewModel::CurveB:
        return Weighting::B;
    case SplViewModel::CurveC:
        return Weighting::C;
    case SplViewModel::CurveZ:
        return Weighting::Z;
    }
    return Weighting::A;
}

QString curveLetter(SplViewModel::Curve curve)
{
    static const char *letters[] = {"A", "B", "C", "Z"};
    return QLatin1String(letters[curve]);
}

// math::Leq's names: "  1 min", " 10 min", "120 min"
QString leqTimeName(int minutes)
{
    return QStringLiteral("%1 min").arg(minutes, 3);
}

bool holdAllowed(SplViewModel::Quantity quantity)
{
    switch (quantity) {
    case SplViewModel::Rms:
    case SplViewModel::Peak:
    case SplViewModel::Crest:
    case SplViewModel::Leq:
    case SplViewModel::Gain:
        return true;
    default:
        return false;
    }
}

// which of the tile's choices its quantity reads
bool curveAllowed(SplViewModel::Quantity quantity)
{
    return quantity == SplViewModel::Rms || quantity == SplViewModel::Peak || quantity == SplViewModel::Crest
           || quantity == SplViewModel::Leq;
}

bool timeAllowed(SplViewModel::Quantity quantity)
{
    return quantity == SplViewModel::Rms || quantity == SplViewModel::Peak || quantity == SplViewModel::Crest;
}

// §7's defaults: LAeq 10 min, LA Fast, LCpeak (maximum since reset), LCeq 10 min
std::vector<SplViewModel::Tile> defaultTiles()
{
    SplViewModel::Tile laeq;
    laeq.quantity = SplViewModel::Leq;
    SplViewModel::Tile laf;
    SplViewModel::Tile lcpeak;
    lcpeak.quantity = SplViewModel::Peak;
    lcpeak.curve = SplViewModel::CurveC;
    lcpeak.hold = true;
    SplViewModel::Tile lceq;
    lceq.quantity = SplViewModel::Leq;
    lceq.curve = SplViewModel::CurveC;
    return {laeq, laf, lcpeak, lceq};
}

// A fifth to eighth tile, when the count grows.
SplViewModel::Tile extraTile(int index)
{
    SplViewModel::Tile tile;
    switch (index) {
    case 4:
        tile.time = SplViewModel::Slow;   // LA Slow
        break;
    case 5:
        tile.quantity = SplViewModel::Peak;   // LZpeak
        tile.curve = SplViewModel::CurveZ;
        break;
    case 6:
        tile.quantity = SplViewModel::Crest;
        break;
    default:
        tile.quantity = SplViewModel::Clock;
        break;
    }
    return tile;
}

QJsonObject toJson(const SplViewModel::Tile &tile)
{
    return {{"quantity", tile.quantity}, {"curve", tile.curve},    {"time", tile.time}, {"leqMinutes", tile.leqMinutes},
            {"hold", tile.hold},         {"limitOn", tile.limitOn}, {"limit", tile.limit}};
}

SplViewModel::Tile fromJson(const QJsonObject &object)
{
    SplViewModel::Tile tile;
    tile.quantity = static_cast<SplViewModel::Quantity>(std::clamp(object["quantity"].toInt(), 0, int(SplViewModel::Clock)));
    tile.curve = static_cast<SplViewModel::Curve>(std::clamp(object["curve"].toInt(), 0, int(SplViewModel::CurveZ)));
    tile.time = static_cast<SplViewModel::Time>(std::clamp(object["time"].toInt(), 0, int(SplViewModel::Slow)));
    const int minutes = object["leqMinutes"].toInt(10);
    tile.leqMinutes = LEQ_MINUTES.contains(minutes) ? minutes : 10;
    tile.hold = object["hold"].toBool() && holdAllowed(tile.quantity);
    tile.limitOn = object["limitOn"].toBool();
    // the limit field's range (SplTile.qml)
    tile.limit = std::clamp(object["limit"].toDouble(), -200.0, 200.0);
    return tile;
}

} // namespace

SplViewModel::SplViewModel(TracesViewModel &traces, Settings &settings, QObject *parent)
    : QAbstractListModel(parent), m_traces(traces), m_settings(settings)
{
    load();

    m_updateTimer.setInterval(UPDATE_MS);
    connect(&m_updateTimer, &QTimer::timeout, this, &SplViewModel::update);
    m_updateTimer.start();
    m_secondTimer.setInterval(1000);
    connect(&m_secondTimer, &QTimer::timeout, this, &SplViewModel::addSecond);
    m_secondTimer.start();
    m_readingTimer.setInterval(100);
    connect(&m_readingTimer, &QTimer::timeout, this, &SplViewModel::readCalibration);
    m_clock.start();

    connect(&m_traces, &TracesViewModel::selectionChanged, this, &SplViewModel::follow);
    connect(&m_traces, &TracesViewModel::countChanged, this, &SplViewModel::follow);
    connect(&m_traces, &QAbstractItemModel::modelReset, this, &SplViewModel::follow);
    follow();
}

SplViewModel::~SplViewModel()
{
    for (const auto &connection : std::as_const(m_sourceConnections)) {
        disconnect(connection);
    }
}

int SplViewModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_tiles.size());
}

QVariant SplViewModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= rowCount()) {
        return {};
    }
    const auto &state = m_tiles.at(static_cast<size_t>(index.row()));
    const auto &tile = state.tile;
    switch (role) {
    case TitleRole:
        return titleOf(tile);
    case ValueTextRole:
        return m_source || tile.quantity == Clock ? valueText(tile, state.value) : QStringLiteral("—");
    case UnitRole:
        return unitOf(tile, m_calibrated);
    case OverLimitRole:
        return tile.limitOn && state.value > tile.limit;
    case QuantityRole:
        return tile.quantity;
    case CurveRole:
        return tile.curve;
    case TimeRole:
        return tile.time;
    case LeqMinutesRole:
        return tile.leqMinutes;
    case HoldRole:
        return tile.hold;
    case HoldAllowedRole:
        return holdAllowed(tile.quantity);
    case CurveAllowedRole:
        return curveAllowed(tile.quantity);
    case TimeAllowedRole:
        return timeAllowed(tile.quantity);
    case LimitOnRole:
        return tile.limitOn;
    case LimitRole:
        return tile.limit;
    case AccessibleRole: {
        QStringList parts{titleOf(tile)};
        const auto text = data(index, ValueTextRole).toString();
        const auto unit = unitOf(tile, m_calibrated);
        parts << (unit.isEmpty() ? text : text + QLatin1Char(' ') + unit);
        if (data(index, OverLimitRole).toBool()) {
            parts << tr("over limit");
        }
        return parts.join(QStringLiteral(", "));
    }
    }
    return {};
}

QHash<int, QByteArray> SplViewModel::roleNames() const
{
    return {{TitleRole, "title"},
            {ValueTextRole, "valueText"},
            {UnitRole, "unit"},
            {OverLimitRole, "overLimit"},
            {QuantityRole, "quantity"},
            {CurveRole, "curve"},
            {TimeRole, "time"},
            {LeqMinutesRole, "leqMinutes"},
            {HoldRole, "hold"},
            {HoldAllowedRole, "holdAllowed"},
            {CurveAllowedRole, "curveAllowed"},
            {TimeAllowedRole, "timeAllowed"},
            {LimitOnRole, "limitOn"},
            {LimitRole, "limit"},
            {AccessibleRole, "accessibleText"}};
}

bool SplViewModel::hasSource() const
{
    return static_cast<bool>(m_source);
}

QString SplViewModel::title() const
{
    return m_source ? tr("SPL — %1").arg(m_source->name()) : tr("SPL");
}

bool SplViewModel::calibrated() const
{
    return m_calibrated;
}

void SplViewModel::setTileCount(int count)
{
    count = std::clamp(count, MIN_TILES, MAX_TILES);
    const int now = rowCount();
    if (count == now) {
        return;
    }
    if (count > now) {
        beginInsertRows({}, now, count - 1);
        for (int i = now; i < count; ++i) {
            TileState state;
            state.tile = extraTile(i);
            configure(state);
            state.value = read(state);
            m_tiles.push_back(std::move(state));
        }
        endInsertRows();
    } else {
        beginRemoveRows({}, count, now - 1);
        m_tiles.resize(static_cast<size_t>(count));
        endRemoveRows();
    }
    save();
    emit tileCountChanged();
}

QList<Charts::ChartTrace *> SplViewModel::levelTraces() const
{
    if (!m_source || !m_followTraces) {
        return {};
    }
    auto *trace = m_traces.chartTrace(m_traces.rowOf(m_source->uuid()));
    return trace ? QList<Charts::ChartTrace *>{trace} : QList<Charts::ChartTrace *>{};
}

QStringList SplViewModel::quantityNames() const
{
    return {tr("RMS level"), tr("Peak"), tr("Crest factor"), tr("THD+N"), tr("Leq"), tr("Gain"), tr("Delay"), tr("Time")};
}

QStringList SplViewModel::curveNames() const
{
    return {tr("A"), tr("B"), tr("C"), tr("Z")};
}

// OSM's meters average over a rectangular window: not IEC 61672's
// exponential time weighting, so not named like it (§7)
QStringList SplViewModel::timeNames() const
{
    return {tr("Fast (125 ms average)"), tr("Slow (1 s average)")};
}

QList<int> SplViewModel::leqMinutes() const
{
    return LEQ_MINUTES;
}

SplViewModel::Tile SplViewModel::tile(int index) const
{
    return index >= 0 && index < rowCount() ? m_tiles.at(static_cast<size_t>(index)).tile : Tile{};
}

float SplViewModel::value(int index) const
{
    return index >= 0 && index < rowCount() ? m_tiles.at(static_cast<size_t>(index)).value
                                            : std::numeric_limits<float>::quiet_NaN();
}

Analysis::LevelSelection SplViewModel::selection(const Tile &tile, bool calibrated)
{
    Analysis::LevelSelection selection;
    switch (tile.quantity) {
    case Rms:
        selection.quantity = Analysis::LevelQuantity::RMS;
        break;
    case Peak:
        selection.quantity = Analysis::LevelQuantity::Peak;
        break;
    case Crest:
        selection.quantity = Analysis::LevelQuantity::Crest;
        break;
    case Thdn:
        selection.quantity = Analysis::LevelQuantity::THDN;
        break;
    case Leq:
        selection.quantity = Analysis::LevelQuantity::Leq;
        break;
    case Gain:
        selection.quantity = Analysis::LevelQuantity::Gain;
        break;
    case Delay:
    case Clock:
        selection.quantity = Analysis::LevelQuantity::Delay;
        break;
    }
    selection.curve = engineCurve(tile.curve);
    selection.time = tile.time == Fast ? Meter::Fast : Meter::Slow;
    selection.scale = calibrated ? Analysis::LevelScale::SPL : Analysis::LevelScale::dBFS;
    return selection;
}

QString SplViewModel::titleOf(const Tile &tile)
{
    const auto letter = curveLetter(tile.curve);
    const auto time = tile.time == Fast ? tr("Fast") : tr("Slow");
    QString title;
    switch (tile.quantity) {
    case Rms:
        title = tr("L%1 %2").arg(letter, time);
        break;
    case Peak:
        title = tr("L%1peak %2").arg(letter, time);
        break;
    case Crest:
        title = tr("Crest factor %1 %2").arg(letter, time);
        break;
    case Thdn:
        title = tr("THD+N");
        break;
    case Leq:
        title = tr("L%1eq %2 min").arg(letter).arg(tile.leqMinutes);
        break;
    case Gain:
        title = tr("Gain");
        break;
    case Delay:
        title = tr("Delay");
        break;
    case Clock:
        title = tr("Time");
        break;
    }
    return tile.hold && holdAllowed(tile.quantity) ? tr("%1 (max)").arg(title) : title;
}

// OSM's MeterPlot: one decimal, the clock to the minute. THD+N is the
// engine's percent, with two decimals below 1 %: OSM wrote those as
// "percent × 1000 ‰", 100 times the value (U21; open question 21 settled
// on percent)
QString SplViewModel::valueText(const Tile &tile, float value)
{
    if (tile.quantity == Clock) {
        return QTime::currentTime().toString(QStringLiteral("HH:mm"));
    }
    if (std::isnan(value)) {
        return QStringLiteral("—");
    }
    if (std::isinf(value)) {
        return value < 0 ? QStringLiteral("−∞") : QStringLiteral("∞");
    }
    if (tile.quantity == Thdn && value < 1) {
        return Format::number(static_cast<double>(value), 2);
    }
    return Format::number(static_cast<double>(value), 1);
}

QString SplViewModel::unitOf(const Tile &tile, bool calibrated)
{
    switch (tile.quantity) {
    case Rms:
    case Peak:
    case Leq:
        return calibrated ? tr("dB SPL") : tr("dBFS");
    case Crest:
    case Gain:
        return tr("dB");
    case Thdn:
        return QStringLiteral("%");
    case Delay:
        return tr("ms");
    case Clock:
        break;
    }
    return {};
}

void SplViewModel::setTile(int index, int quantity, int curve, int time, int leqMinutes, bool hold)
{
    if (index < 0 || index >= rowCount()) {
        return;
    }
    auto &state = m_tiles[static_cast<size_t>(index)];
    Tile tile = state.tile;
    tile.quantity = static_cast<Quantity>(std::clamp(quantity, 0, int(Clock)));
    tile.curve = static_cast<Curve>(std::clamp(curve, 0, int(CurveZ)));
    tile.time = static_cast<Time>(std::clamp(time, 0, int(Slow)));
    tile.leqMinutes = LEQ_MINUTES.contains(leqMinutes) ? leqMinutes : 10;
    tile.hold = hold && holdAllowed(tile.quantity);
    const bool changed = tile.quantity != state.tile.quantity || tile.curve != state.tile.curve
                         || tile.time != state.tile.time || tile.leqMinutes != state.tile.leqMinutes
                         || tile.hold != state.tile.hold;
    if (!changed) {
        return;
    }
    state.tile = tile;
    configure(state);
    state.value = read(state);
    save();
    emit dataChanged(this->index(index), this->index(index));
}

void SplViewModel::setLimit(int index, bool on, double limit)
{
    if (index < 0 || index >= rowCount()) {
        return;
    }
    auto &tile = m_tiles[static_cast<size_t>(index)].tile;
    if (tile.limitOn == on && tile.limit == limit) {
        return;
    }
    tile.limitOn = on;
    tile.limit = limit;
    save();
    emit dataChanged(this->index(index), this->index(index), {LimitOnRole, LimitRole, OverLimitRole, AccessibleRole});
}

void SplViewModel::reset()
{
    for (auto &state : m_tiles) {
        configure(state);
        state.value = read(state);
    }
    if (!m_tiles.empty()) {
        emit dataChanged(index(0), index(rowCount() - 1));
    }
}

void SplViewModel::update()
{
    if (m_tiles.empty()) {
        return;
    }
    for (auto &state : m_tiles) {
        float value = read(state);
        if (state.tile.hold && !std::isnan(value)) {
            value = state.hold.apply(value);
        }
        state.value = value;
    }
    emit dataChanged(index(0), index(rowCount() - 1), {ValueTextRole, UnitRole, OverLimitRole, AccessibleRole});
}

void SplViewModel::addSecond()
{
    if (!m_source || !m_source->active()) {
        return;
    }
    for (auto &state : m_tiles) {
        if (state.tile.quantity == Leq) {
            state.leq->addSecond(*m_source);
        }
    }
}

void SplViewModel::setSource(const Shared::Source &source)
{
    m_followTraces = false;
    setFollowed(source);
}

Shared::Source SplViewModel::source() const
{
    return m_source;
}

// --- Calibrate SPL

QString SplViewModel::calibrationTitle() const
{
    auto *measurement = dynamic_cast<Measurement *>(m_source.get());
    if (!measurement) {
        return tr("Calibrate SPL");
    }
    return tr("Calibrate SPL — %1 (In %2)").arg(measurement->name()).arg(measurement->dataChanel() + 1);
}

double SplViewModel::calibratorLevel() const
{
    return m_calibratorLevel;
}

void SplViewModel::setCalibratorLevel(double dB)
{
    if (m_calibratorLevel == dB) {
        return;
    }
    m_calibratorLevel = dB;
    emit readingChanged();
}

QString SplViewModel::readingText() const
{
    if (m_readings.empty() || !std::isfinite(m_readings.back().dBFS)) {
        return QStringLiteral("—");
    }
    return Format::dB(static_cast<double>(m_readings.back().dBFS), 1);
}

double SplViewModel::readingFraction() const
{
    if (m_readings.empty() || !std::isfinite(m_readings.back().dBFS)) {
        return 0;
    }
    return std::clamp((static_cast<double>(m_readings.back().dBFS) + 80) / 80, 0.0, 1.0);
}

bool SplViewModel::steady() const
{
    if (m_readings.empty() || m_readings.back().ms - m_readings.front().ms < STEADY_MS) {
        return false;
    }
    float low = std::numeric_limits<float>::infinity();
    float high = -std::numeric_limits<float>::infinity();
    for (const auto &reading : m_readings) {
        if (!std::isfinite(reading.dBFS)) {
            return false;
        }
        low = std::min(low, reading.dBFS);
        high = std::max(high, reading.dBFS);
    }
    return high - low <= STEADY_DB;
}

QString SplViewModel::afterText() const
{
    auto *measurement = dynamic_cast<Measurement *>(m_source.get());
    if (!measurement || m_readings.empty() || !std::isfinite(m_readings.back().dBFS)) {
        return {};
    }
    // applyAutoGain(): gain = reference − level + gain, with reference =
    // calibrator − 140; an input at 0 dBFS then reads 140 + gain dB SPL
    const double gain = m_calibratorLevel - Analysis::SPL_OFFSET - static_cast<double>(m_readings.back().dBFS)
                        + static_cast<double>(measurement->gain());
    return tr("0 dBFS = %1").arg(Format::dB(Analysis::SPL_OFFSET + gain, 1, tr("dB SPL")));
}

void SplViewModel::startCalibration()
{
    // a reading needs the measurement running: Start, as the toolbar's
    // button does, and not paused (D68)
    if (m_followTraces && m_source) {
        m_traces.setPaused(m_traces.rowOf(m_source->uuid()), false);
        if (!m_traces.measuring()) {
            m_traces.startAll();
        }
    }
    m_readings.clear();
    m_readingTimer.start();
    readCalibration();
}

void SplViewModel::stopCalibration()
{
    m_readingTimer.stop();
    m_readings.clear();
    emit readingChanged();
}

bool SplViewModel::calibrate()
{
    auto measurement = std::dynamic_pointer_cast<Measurement>(m_source);
    if (!measurement || !steady()) {
        return false;
    }
    const float reference = static_cast<float>(m_calibratorLevel) - Analysis::SPL_OFFSET;
    m_traces.recordEdit({measurement->uuid()}, tr("Calibrate SPL of %1").arg(m_traces.quotedName(measurement->uuid())),
                        {}, [&]() {
                            measurement->applyAutoGain(reference);
                        });
    m_readings.clear();
    emit readingChanged();
    return true;
}

void SplViewModel::addReading(float dBFS, qint64 ms)
{
    if (dBFS < NO_SIGNAL_DBFS) {
        dBFS = -std::numeric_limits<float>::infinity();
    }
    m_readings.push_back({dBFS, ms});
    // keep STEADY_MS and the reading before it
    while (m_readings.size() > 2 && ms - m_readings.at(1).ms >= STEADY_MS) {
        m_readings.erase(m_readings.begin());
    }
    emit readingChanged();
}

// --- private

void SplViewModel::follow()
{
    if (!m_followTraces) {
        return;
    }
    Shared::Source source;
    const int current = m_traces.currentIndex();
    if (current >= 0 && m_traces.kind(current) == TracesViewModel::Live) {
        source = m_traces.source(current);
    } else {
        for (int row = 0; row < m_traces.rowCount(); ++row) {
            if (m_traces.kind(row) == TracesViewModel::Live) {
                source = m_traces.source(row);
                break;
            }
        }
    }
    setFollowed(source);
}

void SplViewModel::setFollowed(const Shared::Source &source)
{
    if (source == m_source) {
        return;
    }
    for (const auto &connection : std::as_const(m_sourceConnections)) {
        disconnect(connection);
    }
    m_sourceConnections.clear();
    m_source = source;
    if (m_source) {
        m_sourceConnections << connect(m_source.get(), &Abstract::Source::nameChanged, this, &SplViewModel::sourceChanged);
        if (auto *measurement = dynamic_cast<Measurement *>(m_source.get())) {
            m_sourceConnections << connect(measurement, &Measurement::gainChanged, this, &SplViewModel::gainChanged);
            m_sourceConnections << connect(measurement, &Measurement::dataChanelChanged, this, &SplViewModel::sourceChanged);
        }
    }
    // Leq and holds belong to the source they measured
    for (auto &state : m_tiles) {
        configure(state);
    }
    m_readings.clear();
    updateCalibrated();
    update();
    emit sourceChanged();
    emit readingChanged();
}

void SplViewModel::configure(TileState &state)
{
    state.leq = std::make_unique<Analysis::LeqMeter>();
    state.leq->setCurve(engineCurve(state.tile.curve));
    state.leq->setTime(leqTimeName(state.tile.leqMinutes));
    state.hold.reset();
}

float SplViewModel::read(const TileState &state) const
{
    if (state.tile.quantity == Clock || !m_source) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    if (state.tile.quantity == Leq) {
        // LeqMeter gives dB SPL, as OSM showed it; uncalibrated, the same
        // level in dBFS (§7: nothing reads dB SPL before calibration)
        const float value = state.leq->value();
        return m_calibrated ? value : value - Analysis::SPL_OFFSET;
    }
    return Analysis::currentLevel(*m_source, selection(state.tile, m_calibrated));
}

QJsonArray SplViewModel::tilesJson() const
{
    QJsonArray tiles;
    for (const auto &state : m_tiles) {
        tiles.append(toJson(state.tile));
    }
    return tiles;
}

void SplViewModel::setTilesJson(const QJsonArray &tiles)
{
    beginResetModel();
    fill(tiles);
    for (auto &state : m_tiles) {
        state.value = read(state);
    }
    endResetModel();
    save();
    emit tileCountChanged();
}

void SplViewModel::save() const
{
    m_settings.setSplTiles(QString::fromUtf8(QJsonDocument(tilesJson()).toJson(QJsonDocument::Compact)));
}

void SplViewModel::load()
{
    fill(QJsonDocument::fromJson(m_settings.splTiles().toUtf8()).array());
}

void SplViewModel::fill(const QJsonArray &tiles)
{
    std::vector<Tile> list;
    for (const auto &value : tiles) {
        if (list.size() < MAX_TILES) {
            list.push_back(fromJson(value.toObject()));
        }
    }
    if (list.empty()) {
        list = defaultTiles();
    }
    m_tiles.clear();
    for (const auto &tile : list) {
        TileState state;
        state.tile = tile;
        configure(state);
        m_tiles.push_back(std::move(state));
    }
}

// Leq and holds measured at the old gain would mix two scales: they start
// over, as after Reset (D68)
void SplViewModel::gainChanged()
{
    updateCalibrated();
    reset();
}

void SplViewModel::updateCalibrated()
{
    auto *measurement = dynamic_cast<Measurement *>(m_source.get());
    const bool calibrated = measurement && measurement->gain() != 0.f;
    if (calibrated == m_calibrated) {
        return;
    }
    m_calibrated = calibrated;
    // the holds held values on the other scale
    for (auto &state : m_tiles) {
        state.hold.reset();
    }
    update();
    emit calibratedChanged();
}

void SplViewModel::readCalibration()
{
    auto *measurement = dynamic_cast<Measurement *>(m_source.get());
    if (!measurement || !measurement->active()) {
        if (!m_readings.empty()) {
            m_readings.clear();
            emit readingChanged();
        }
        return;
    }
    addReading(measurement->level(Weighting::A, Meter::Slow), m_clock.elapsed());
}
