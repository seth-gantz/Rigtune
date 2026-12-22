// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_TRACESVIEWMODEL_H
#define APP_TRACESVIEWMODEL_H

#include <functional>
#include <limits>
#include <memory>
#include <vector>

#include <QAbstractListModel>
#include <QJsonObject>
#include <QPointer>
#include <QTimer>
#include <QUuid>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "analysis/bandlevels.h"
#include "charttrace.h"
#include "persistence/osmfile.h"
#include "shared/source_shared.h"
#include "traceviewmodel.h"

class SourceList;
class Measurement;
class AppearanceViewModel;
class DeviceListViewModel;
class UndoViewModel;

// What a new live measurement listens to: plain values, no settings
// (ARCHITECTURE §4's MeasurementConfig, the part Phase 3 needs).
struct MeasurementConfig {
    QString name;
    QString deviceId;
    unsigned int micChannel = 0;
    // a channel, INTERNAL_REFERENCE (the generator's own signal) or
    // NO_REFERENCE (RTA only, DESIGN.md §5.6)
    int referenceChannel = 1;
    int delay = 0;   // samples

    static constexpr int INTERNAL_REFERENCE = -1;
    static constexpr int NO_REFERENCE = -2;
};

// The Traces panel (DESIGN.md §5.6) over the engine's source list:
// sections, selection, colours, the quality badge, visibility, order, and
// the trace commands. Selection, visibility, order and palette slots are
// interface state, kept here and saved in the session's `app` part
// (ARCHITECTURE T5); the engine keeps each source's colour, because .osm
// files carry it.
class TracesViewModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int liveCount READ liveCount NOTIFY countChanged)
    Q_PROPERTY(int snapshotCount READ snapshotCount NOTIFY countChanged)
    Q_PROPERTY(int visibleCount READ visibleCount NOTIFY visibilityChanged)
    Q_PROPERTY(int hiddenCount READ hiddenCount NOTIFY visibilityChanged)
    Q_PROPERTY(int selectionCount READ selectionCount NOTIFY selectionChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY selectionChanged)
    Q_PROPERTY(TraceViewModel *current READ current CONSTANT)
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY showHiddenChanged)
    Q_PROPERTY(int hoveredIndex READ hoveredIndex WRITE setHoveredIndex NOTIFY hoveredIndexChanged)
    Q_PROPERTY(bool measuring READ measuring NOTIFY measuringChanged)
    Q_PROPERTY(bool anySignal READ anySignal NOTIFY qualityChanged)
    // What the plots draw: every visible trace, bottom row first, so the
    // top row is drawn last, on top (§5.6).
    Q_PROPERTY(QList<Charts::ChartTrace *> chartTraces READ chartTraces NOTIFY chartTracesChanged)
    // The same without the RTA-only measurements, for the plots that need a
    // reference (magnitude, phase, coherence, group delay, impulse, step).
    Q_PROPERTY(QList<Charts::ChartTrace *> transferTraces READ transferTraces NOTIFY chartTracesChanged)
    // The spectrogram's one trace: the selected live measurement (§5.2).
    Q_PROPERTY(Charts::ChartTrace *spectrogramTrace READ spectrogramTrace NOTIFY selectionChanged)

public:
    enum Kind { Live, Snapshot, Average, Difference, Other };
    Q_ENUM(Kind)
    enum Quality { NoQuality, Poor, Fair, Good };
    Q_ENUM(Quality)

    enum Role {
        UuidRole = Qt::UserRole + 1,
        NameRole,
        ColorRole,
        KindRole,
        KindLabelRole,       // "live", "snapshot", "average"...
        SectionRole,         // "live" or "snapshots"
        VisibleRole,
        ListedRole,          // shown in the panel: visible, or Show hidden is on
        SelectedRole,
        CurrentRole,
        QualityRole,         // Quality
        QualityPercentRole,
        RtaOnlyRole,
        PausedRole,
        MeasuringRole,
        EditableRole,        // v1 can edit it (not a v1.1 type)
        AccessibleRole,      // "Main L, live measurement, quality good 97 percent, visible"
        SlotRole,
        GroupRole,           // "Group / Inner group" for a member of an OSM group (D67), or ""
    };

    TracesViewModel(std::shared_ptr<SourceList> sources, AppearanceViewModel &appearance,
                    DeviceListViewModel &inputs, QObject *parent = nullptr);
    ~TracesViewModel() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    QHash<int, QByteArray> roleNames() const override;

    int liveCount() const;
    int snapshotCount() const;
    int visibleCount() const;
    int hiddenCount() const;
    int selectionCount() const;
    int currentIndex() const;
    TraceViewModel *current() const;
    bool showHidden() const;
    void setShowHidden(bool show);
    int hoveredIndex() const;
    void setHoveredIndex(int row);
    bool measuring() const;
    bool anySignal() const;   // a measuring trace has coherent data
    QList<Charts::ChartTrace *> chartTraces() const;
    QList<Charts::ChartTrace *> transferTraces() const;
    Charts::ChartTrace *spectrogramTrace() const;

    // --- selection (§5.6)
    enum SelectMode { Single, Toggle, Range };
    Q_ENUM(SelectMode)
    Q_INVOKABLE void select(int row, int mode = Single);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void selectNext();
    Q_INVOKABLE void selectPrevious();
    Q_INVOKABLE QList<int> selectedRows() const;
    Q_INVOKABLE int rowOf(const QUuid &uuid) const;
    // the row a plot's trace belongs to, or -1 (a difference trace, null)
    Q_INVOKABLE int rowOfChart(const Charts::ChartTrace *chart) const;
    void selectUuid(const QUuid &uuid);

    // --- per-trace commands
    Q_INVOKABLE void rename(int row, const QString &name);
    Q_INVOKABLE void setVisible(int row, bool visible);
    Q_INVOKABLE void setSlot(int row, int slot);
    Q_INVOKABLE void setCustomColor(int row, const QColor &color);
    Q_INVOKABLE void setPaused(int row, bool paused);
    Q_INVOKABLE bool moveUp(int row);
    Q_INVOKABLE bool moveDown(int row);
    Q_INVOKABLE bool move(int from, int to);   // within a section only
    Q_INVOKABLE int duplicate(int row);
    Q_INVOKABLE QStringList dependentsOf(const QList<int> &rows) const;
    // The question before deleting rows that computed traces use (§5.6):
    // "Average 1 uses Main L. Delete both?"; empty when nothing depends on
    // them.
    Q_INVOKABLE QString deleteQuestion(const QList<int> &rows) const;
    Q_INVOKABLE void remove(const QList<int> &rows);
    Q_INVOKABLE void removeSelected();
    Q_INVOKABLE void hideSelected();
    Q_INVOKABLE void showAll();
    Q_INVOKABLE int storeSnapshot(int row);
    Q_INVOKABLE int storeSelectedOrAll();   // §5.1: the selected live measurements, or every one
    Q_INVOKABLE int storeAllLive();
    Q_INVOKABLE int averageSelected();
    // The trace of a one-snapshot or equaliser OSM 1.5 file (`root` is the
    // file's object), added as an undo step; a UUID the session has
    // already gets a new one. -1 if `root` is neither.
    int addFromFile(const QJsonObject &root);
    // A session's groups from an OSM file (D67): their members are rows,
    // named with the group as a prefix; saving puts them back.
    void setGroups(const QList<OsmFile::Group> &groups);
    const QList<OsmFile::Group> &groups() const;
    // Compare's "Keep difference as a trace" (§8): A − B in dB, an undo step.
    int addDifference(const QUuid &a, const QUuid &b);
    // An imported snapshot (§15): a colour slot of its own, selected, as an
    // "Add 'name'" undo step.
    int addImported(const Shared::Source &source);
    // Compare (§8): A and B at full strength and every other trace dimmed
    // to DIMMED; `hidden` (A or B, for Before or After) is not drawn. Null
    // uuids end it.
    void setCompare(const QUuid &a, const QUuid &b, const QUuid &hidden);
    // The order traces were made in (the source list's): larger is newer.
    int creationOrder(int row) const;
    // Applies the measurement's estimated delay, then checks the quality
    // badge FIND_DELAY_CHECK ms later; below Fair it puts the old delay
    // back and emits delayNotFound (DESIGN.md §5.7, D45). Returns the
    // message at once when there is nothing to find, else an empty string.
    Q_INVOKABLE QString findDelay(int row);
    Q_INVOKABLE void resetAverages();
    // D63: once Play's fade-in ends, the measuring transfer functions
    // (a reference input or the internal reference, not RTA only, not
    // paused). Returns how many were reset.
    int resetTransferFunctionAverages();
    void resetAverage(int row);   // one live measurement's
    // Start (Space): every live measurement that is not paused. Measuring
    // lasts until stopAll(), or until no live measurement is left running
    // or paused (a lost device, the last one deleted).
    Q_INVOKABLE void startAll();
    Q_INVOKABLE void stopAll();
    Q_INVOKABLE int newMeasurement();   // like the current live one, or the first device

    int addMeasurement(const MeasurementConfig &config);
    Shared::Source source(int row) const;
    Charts::ChartTrace *chartTrace(int row) const;   // the row's trace in the plots, or nullptr
    Measurement *measurement(int row) const;
    Kind kind(int row) const;
    bool isRtaOnly(int row) const;
    void setRtaOnly(int row, bool rtaOnly);
    QString measuredWith(int row) const;  // a snapshot's "Measured with" (D46)
    // The file a measurement's calibration curve was loaded from, for I/O
    // presets (D69); empty for a curve that came in a session file.
    QString calibrationFile(int row) const;
    void setCalibrationFile(const QUuid &uuid, const QString &path);
    float meanCoherence(int row) const;   // the badge's number, 0-1; NaN without data
    void updateQuality();                 // also every second while measuring
    QStringList liveDevices() const;      // devices of the live measurements, first first
    QList<int> liveChannels(const QString &deviceId) const;   // their mic and reference inputs

    // --- undo (§14)
    void setUndo(UndoViewModel *undo);
    UndoViewModel *undo() const;
    QUuid uuidAt(int row) const;
    // What an edit step puts back: the source's settings (its writable
    // properties but `active` and `sampleRate`, and "@calibration", a
    // measurement's curve) and the panel's ("@visible", "@slot",
    // "@rtaOnly"). Pausing is starting and stopping, which is not undone.
    // A step keeps only the values it changed, so undoing it leaves
    // changes made outside the history (the Setup assistant's) alone.
    struct TraceState {
        QUuid uuid;
        QVariantMap values;
        bool operator==(const TraceState &other) const;
        bool operator!=(const TraceState &other) const { return !(*this == other); }
    };
    TraceState traceState(const QUuid &uuid) const;
    void applyTraceState(const TraceState &state);
    // Keeps the values that differ between the two.
    static void keepChanged(TraceState &before, TraceState &after);
    // `before` and `after` followed by `nextBefore` and `nextAfter`, as one.
    static void join(TraceState &before, TraceState &after, const TraceState &nextBefore,
                     const TraceState &nextAfter);
    // Runs `change` and records what it did to the traces `uuids` as one
    // step named `text`; steps with the same non-empty `mergeKey` merge
    // (§14). Changes made inside another recorded change, or while a step
    // is undone or redone, are not recorded apart.
    void recordEdit(const QList<QUuid> &uuids, const QString &text, const QString &mergeKey,
                    const std::function<void()> &change);
    // Records traces that were just added as one step: undo takes them out.
    void recordAdded(const QString &text, const QList<QUuid> &uuids);
    // A deleted trace kept for undo: the source itself, its row and its
    // panel state.
    struct TakenTrace {
        Shared::Source source;
        int row = -1;
        QJsonObject panel;
    };
    QList<TakenTrace> takeTraces(const QList<QUuid> &uuids);
    void restoreTraces(const QList<TakenTrace> &traces);
    QList<QUuid> order() const;
    void setOrder(const QList<QUuid> &order);
    QString quotedName(const QUuid &uuid) const;   // "'Main L'"

    // the session's `app.traces` part
    QJsonObject toJson() const;
    void fromJson(const QJsonObject &object);
    void clear();

    QString kindLabel(int row) const;   // refines Other: "filter", "sum"...
    static QString kindLabel(Kind kind);
    static QString qualityWord(int quality);
    QString uniqueName(const QString &base) const;   // "Average 1" -> "Average 2"...

    static constexpr int QUALITY_INTERVAL = 1000;   // ms, §5.6
    // Long averaging (low-pass 0.25 Hz, time constant 0.64 s) settles to
    // 1 % in 3 s, so the badge then reflects the new delay.
    static constexpr int FIND_DELAY_CHECK = 3000;   // ms
    static constexpr qreal WIDTH = 2;            // §9.4
    static constexpr qreal SELECTED_WIDTH = 3;
    static constexpr qreal DIMMED = 0.35;        // §5.6, hover

signals:
    void countChanged();
    void selectionChanged();
    void visibilityChanged();
    void showHiddenChanged();
    void hoveredIndexChanged();
    void measuringChanged();
    void qualityChanged();
    void chartTracesChanged();
    void edited();                       // anything a session saves changed
    void message(QString text);          // for a banner
    // a snapshot was stored (§5.1): the toolbar shows its name and the
    // panel flashes its row
    void snapshotStored(int row, QString name);
    void delayFound(QUuid uuid);
    void delayNotFound(QUuid uuid, QString text);

private:
    struct Trace {
        Shared::Source source;
        Kind kind = Other;
        bool visible = true;
        bool paused = false;
        bool rtaOnly = false;
        bool selected = false;
        bool live = true;   // the section, fixed when the trace is added
        int slot = -1;
        float coherence = std::numeric_limits<float>::quiet_NaN();
        QString measuredWith;   // snapshots made here (D46)
        QString calibrationFile;   // where a measurement's curve came from (D69)
        QPointer<Charts::ChartTrace> chart;
        QList<QMetaObject::Connection> connections;
    };

    void onAppended(const Shared::Source &source);
    void onRemoved(const QUuid &uuid);
    void onActiveChanged(const QUuid &uuid);
    void insertTrace(const Shared::Source &source);
    bool liveSection(const Shared::Source &source, Kind kind) const;
    static Kind kindOf(const Shared::Source &source);
    int freeSlot(bool everyTrace = false) const;
    void applySlotColor(Trace &trace);
    void syncChart(int row);
    void syncCharts();
    void rowChanged(int row, const QList<int> &roles = {});
    void allRowsChanged(const QList<int> &roles);
    void selectionUpdated();
    bool valid(int row) const;
    bool listed(int row) const;
    int firstSelected() const;
    int neighbourInSection(int row, int step) const;   // the next listed row
    void updateMeasuring();
    QString accessibleText(int row) const;
    int quality(int row) const;
    QList<QUuid> withDependents(const QList<int> &rows) const;
    bool recording() const;   // a change now is a new undo step
    void setVisibleRow(int row, bool visible);
    int storeSnapshots(const QList<QUuid> &live);
    bool moveRow(int from, int to);
    QJsonObject panelJson(const Trace &trace) const;
    void applyPanelJson(Trace &trace, const QJsonObject &item);

    std::shared_ptr<SourceList> m_sources;
    AppearanceViewModel &m_appearance;
    DeviceListViewModel &m_inputs;
    QList<Trace> m_traces;
    TraceViewModel *m_current;
    QTimer m_qualityTimer;
    mutable std::vector<Analysis::Band> m_bands;
    int m_currentRow = -1;
    int m_hovered = -1;
    bool m_showHidden = false;
    bool m_running = false;    // Start pressed and not stopped
    bool m_measuring = false;  // what measuring() last reported
    UndoViewModel *m_undo = nullptr;
    int m_recordDepth = 0;     // inside recordEdit()
    bool m_assignSlot = false; // the next appended source takes a free slot
    bool m_slotOfAll = false;  // ...free among all traces, not only LIVE's (an import)
    QUuid m_slotFrom;          // ... or this source's slot (snapshots)
    QUuid m_compareA;          // Compare's traces (§8)
    QUuid m_compareB;
    QUuid m_compareHidden;
    QList<OsmFile::Group> m_groups;
    QHash<QUuid, QString> m_groupPaths;   // member -> "Group / Inner group"
};

#endif // APP_TRACESVIEWMODEL_H
