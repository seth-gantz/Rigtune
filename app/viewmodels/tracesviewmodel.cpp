// SPDX-License-Identifier: GPL-3.0-or-later
#include "tracesviewmodel.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <QDateTime>
#include <QJsonArray>
#include <QLocale>
#include <QMetaProperty>
#include <QRegularExpression>

#include "analysis/quality.h"
#include "appearanceviewmodel.h"
#include "devicelistviewmodel.h"
#include "source/equalizer.h"
#include "source/measurement.h"
#include "source/sourcelist.h"
#include "source/stored.h"
#include "source/union.h"
#include "traceviewmodel.h"
#include "undoviewmodel.h"

namespace {

int percent(float coherence)
{
    return std::isnan(coherence) ? -1 : static_cast<int>(std::lround(coherence * 100.f));
}

using TraceState = TracesViewModel::TraceState;

QList<QUuid> uuidsOf(const QList<TraceState> &states)
{
    QList<QUuid> uuids;
    for (const auto &state : states) {
        uuids.append(state.uuid);
    }
    return uuids;
}

// Settings of some traces changed (§14): undo puts the states before
// back, redo those after. The change was made before the step was pushed.
class EditStep : public MergingStep
{
public:
    EditStep(TracesViewModel &traces, const QString &text, const QString &key, qint64 time,
             QList<TraceState> before, QList<TraceState> after)
        : MergingStep(text, key, time), m_traces(traces), m_before(std::move(before)), m_after(std::move(after))
    {
    }

    void undo() override
    {
        for (const auto &state : std::as_const(m_before)) {
            m_traces.applyTraceState(state);
        }
    }

    void redo() override
    {
        if (m_done) {
            m_done = false;
            return;
        }
        for (const auto &state : std::as_const(m_after)) {
            m_traces.applyTraceState(state);
        }
    }

protected:
    bool absorb(const MergingStep &other) override
    {
        const auto *next = dynamic_cast<const EditStep *>(&other);
        if (!next || uuidsOf(next->m_before) != uuidsOf(m_before)) {
            return false;
        }
        for (qsizetype i = 0; i < m_before.size(); ++i) {
            TracesViewModel::join(m_before[i], m_after[i], next->m_before.at(i), next->m_after.at(i));
        }
        return true;
    }

    bool empty() const override
    {
        return m_before == m_after;
    }

private:
    TracesViewModel &m_traces;
    QList<TraceState> m_before;
    QList<TraceState> m_after;
    bool m_done = true;
};

// Traces added or deleted (§14). The step keeps the traces that are out
// of the list, unchanged, to put them back; it destroys them when the
// history lets it go.
class PresenceStep : public QUndoCommand
{
public:
    // `added`: the traces were just added, and undo takes them out;
    // otherwise the first redo deletes them.
    PresenceStep(TracesViewModel &traces, const QString &text, QList<QUuid> uuids, bool added)
        : QUndoCommand(text), m_traces(traces), m_uuids(std::move(uuids)), m_added(added), m_done(added)
    {
    }

    ~PresenceStep() override
    {
        for (const auto &taken : std::as_const(m_taken)) {
            taken.source->destroy();
        }
    }

    void undo() override
    {
        m_added ? take() : restore();
    }

    void redo() override
    {
        if (m_done) {
            m_done = false;
            return;
        }
        m_added ? restore() : take();
    }

private:
    void take()
    {
        m_taken = m_traces.takeTraces(m_uuids);
    }

    void restore()
    {
        m_traces.restoreTraces(m_taken);
        m_taken.clear();
    }

    TracesViewModel &m_traces;
    QList<QUuid> m_uuids;
    QList<TracesViewModel::TakenTrace> m_taken;
    bool m_added;
    bool m_done;
};

// The panel's order changed (§14).
class OrderStep : public QUndoCommand
{
public:
    OrderStep(TracesViewModel &traces, const QString &text, QList<QUuid> before, QList<QUuid> after)
        : QUndoCommand(text), m_traces(traces), m_before(std::move(before)), m_after(std::move(after))
    {
    }

    void undo() override
    {
        m_traces.setOrder(m_before);
    }

    void redo() override
    {
        if (m_done) {
            m_done = false;
            return;
        }
        m_traces.setOrder(m_after);
    }

private:
    TracesViewModel &m_traces;
    QList<QUuid> m_before;
    QList<QUuid> m_after;
    bool m_done = true;
};

} // namespace

TracesViewModel::TracesViewModel(std::shared_ptr<SourceList> sources, AppearanceViewModel &appearance,
                                 DeviceListViewModel &inputs, QObject *parent)
    : QAbstractListModel(parent),
      m_sources(std::move(sources)),
      m_appearance(appearance),
      m_inputs(inputs),
      m_current(new TraceViewModel(*this, appearance, inputs, this))
{
    m_qualityTimer.setInterval(QUALITY_INTERVAL);
    connect(&m_qualityTimer, &QTimer::timeout, this, &TracesViewModel::updateQuality);

    // Both are emitted while the source list holds its lock: nothing here
    // may lock the list again.
    connect(m_sources.get(), &SourceList::postItemAppended, this, &TracesViewModel::onAppended);
    connect(m_sources.get(), &SourceList::preItemRemoved, this, &TracesViewModel::onRemoved);

    connect(&m_appearance, &AppearanceViewModel::darkChanged, this, [this]() {
        for (auto &trace : m_traces) {
            applySlotColor(trace);
        }
    });

    for (const auto &source : m_sources->items()) {
        if (source) {
            insertTrace(source);
        }
    }
}

TracesViewModel::~TracesViewModel()
{
    for (auto &trace : m_traces) {
        for (const auto &connection : std::as_const(trace.connections)) {
            disconnect(connection);
        }
    }
}

// --- model

int TracesViewModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_traces.size());
}

QVariant TracesViewModel::data(const QModelIndex &index, int role) const
{
    const int row = index.row();
    if (!index.isValid() || !valid(row)) {
        return {};
    }
    const auto &trace = m_traces.at(row);
    switch (role) {
    case Qt::DisplayRole:
    case NameRole:
        return trace.source->name();
    case UuidRole:
        return trace.source->uuid();
    case ColorRole:
        return trace.source->color();
    case KindRole:
        return trace.kind;
    case KindLabelRole:
        return kindLabel(row);
    case SectionRole:
        return trace.live ? QStringLiteral("live") : QStringLiteral("snapshots");
    case VisibleRole:
        return trace.visible;
    case ListedRole:
        return listed(row);
    case SelectedRole:
        return trace.selected;
    case CurrentRole:
        return row == m_currentRow;
    case QualityRole:
        return quality(row);
    case QualityPercentRole:
        return quality(row) == NoQuality ? -1 : percent(trace.coherence);
    case RtaOnlyRole:
        return trace.rtaOnly;
    case PausedRole:
        return trace.paused;
    case MeasuringRole:
        return trace.kind == Live && trace.source->active();
    case EditableRole:
        return trace.kind != Other;
    case AccessibleRole:
        return accessibleText(row);
    case SlotRole:
        return trace.slot;
    case GroupRole:
        return m_groupPaths.value(trace.source->uuid());
    default:
        return {};
    }
}

bool TracesViewModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || !valid(index.row())) {
        return false;
    }
    switch (role) {
    case NameRole:
        rename(index.row(), value.toString());
        return true;
    case VisibleRole:
        setVisible(index.row(), value.toBool());
        return true;
    default:
        return false;
    }
}

QHash<int, QByteArray> TracesViewModel::roleNames() const
{
    // Not "color" or "visible": a delegate's own properties have those names.
    return {
        {UuidRole, "uuid"},
        {NameRole, "name"},
        {ColorRole, "traceColor"},
        {KindRole, "kind"},
        {KindLabelRole, "kindLabel"},
        {SectionRole, "section"},
        {VisibleRole, "shown"},
        {ListedRole, "listed"},
        {SelectedRole, "selected"},
        {CurrentRole, "current"},
        {QualityRole, "quality"},
        {QualityPercentRole, "qualityPercent"},
        {RtaOnlyRole, "rtaOnly"},
        {PausedRole, "paused"},
        {MeasuringRole, "measuring"},
        {EditableRole, "editable"},
        {AccessibleRole, "accessibleText"},
        {SlotRole, "slot"},
        {GroupRole, "group"},
    };
}

// --- counts and state

int TracesViewModel::liveCount() const
{
    return static_cast<int>(std::count_if(m_traces.cbegin(), m_traces.cend(), [](const auto &trace) {
        return trace.kind == Live;
    }));
}

int TracesViewModel::snapshotCount() const
{
    return static_cast<int>(std::count_if(m_traces.cbegin(), m_traces.cend(), [](const auto &trace) {
        return !trace.live;
    }));
}

int TracesViewModel::visibleCount() const
{
    return static_cast<int>(std::count_if(m_traces.cbegin(), m_traces.cend(), [](const auto &trace) {
        return trace.visible;
    }));
}

int TracesViewModel::hiddenCount() const
{
    return rowCount() - visibleCount();
}

int TracesViewModel::selectionCount() const
{
    return static_cast<int>(std::count_if(m_traces.cbegin(), m_traces.cend(), [](const auto &trace) {
        return trace.selected;
    }));
}

int TracesViewModel::currentIndex() const
{
    return m_currentRow;
}

TraceViewModel *TracesViewModel::current() const
{
    return m_current;
}

bool TracesViewModel::showHidden() const
{
    return m_showHidden;
}

void TracesViewModel::setShowHidden(bool show)
{
    if (m_showHidden == show) {
        return;
    }
    m_showHidden = show;
    bool deselected = false;
    if (!show) {
        for (auto &trace : m_traces) {
            if (!trace.visible && trace.selected) {
                trace.selected = false;
                deselected = true;
            }
        }
    }
    allRowsChanged({ListedRole});
    emit showHiddenChanged();
    if (deselected) {
        if (!valid(m_currentRow) || !m_traces.at(m_currentRow).selected) {
            m_currentRow = firstSelected();
        }
        selectionUpdated();
    }
}

int TracesViewModel::hoveredIndex() const
{
    return m_hovered;
}

void TracesViewModel::setHoveredIndex(int row)
{
    if (!valid(row)) {
        row = -1;
    }
    if (m_hovered == row) {
        return;
    }
    m_hovered = row;
    syncCharts();
    emit hoveredIndexChanged();
}

bool TracesViewModel::measuring() const
{
    return m_measuring;
}

bool TracesViewModel::anySignal() const
{
    return std::any_of(m_traces.cbegin(), m_traces.cend(), [](const auto &trace) {
        return trace.kind == Live && !trace.rtaOnly && trace.source->active() && !std::isnan(trace.coherence)
               && trace.coherence >= Analysis::QUALITY_FAIR;
    });
}

QList<Charts::ChartTrace *> TracesViewModel::chartTraces() const
{
    QList<Charts::ChartTrace *> list;
    for (auto it = m_traces.crbegin(); it != m_traces.crend(); ++it) {
        if (it->visible && it->chart) {
            list.append(it->chart.data());
        }
    }
    return list;
}

QList<Charts::ChartTrace *> TracesViewModel::transferTraces() const
{
    QList<Charts::ChartTrace *> list;
    for (auto it = m_traces.crbegin(); it != m_traces.crend(); ++it) {
        if (it->visible && !it->rtaOnly && it->chart) {
            list.append(it->chart.data());
        }
    }
    return list;
}

Charts::ChartTrace *TracesViewModel::chartTrace(int row) const
{
    return valid(row) ? m_traces.at(row).chart.data() : nullptr;
}

int TracesViewModel::rowOfChart(const Charts::ChartTrace *chart) const
{
    if (!chart) {
        return -1;
    }
    for (qsizetype row = 0; row < m_traces.size(); ++row) {
        if (m_traces.at(row).chart == chart) {
            return static_cast<int>(row);
        }
    }
    return -1;
}

Charts::ChartTrace *TracesViewModel::spectrogramTrace() const
{
    if (valid(m_currentRow) && m_traces.at(m_currentRow).kind == Live) {
        return m_traces.at(m_currentRow).chart.data();
    }
    return nullptr;
}

// --- selection

void TracesViewModel::select(int row, int mode)
{
    if (!valid(row) || !listed(row)) {
        return;
    }
    switch (mode) {
    case Toggle:
        m_traces[row].selected = !m_traces.at(row).selected;
        if (m_traces.at(row).selected) {
            m_currentRow = row;
        } else if (m_currentRow == row) {
            m_currentRow = firstSelected();
        }
        break;
    case Range: {
        const int anchor = valid(m_currentRow) ? m_currentRow : row;
        const int from = std::min(anchor, row);
        const int to = std::max(anchor, row);
        for (int i = 0; i < m_traces.size(); ++i) {
            m_traces[i].selected = i >= from && i <= to && listed(i);
        }
        m_currentRow = anchor;
        break;
    }
    default:
        for (int i = 0; i < m_traces.size(); ++i) {
            m_traces[i].selected = i == row;
        }
        m_currentRow = row;
        break;
    }
    selectionUpdated();
}

void TracesViewModel::selectAll()
{
    for (int i = 0; i < m_traces.size(); ++i) {
        m_traces[i].selected = listed(i);
    }
    if (!valid(m_currentRow) || !m_traces.at(m_currentRow).selected) {
        m_currentRow = firstSelected();
    }
    selectionUpdated();
}

void TracesViewModel::clearSelection()
{
    for (auto &trace : m_traces) {
        trace.selected = false;
    }
    m_currentRow = -1;
    selectionUpdated();
}

void TracesViewModel::selectNext()
{
    for (int row = m_currentRow + 1; row < m_traces.size(); ++row) {
        if (listed(row)) {
            select(row);
            return;
        }
    }
}

void TracesViewModel::selectPrevious()
{
    const int start = valid(m_currentRow) ? m_currentRow - 1 : static_cast<int>(m_traces.size()) - 1;
    for (int row = start; row >= 0; --row) {
        if (listed(row)) {
            select(row);
            return;
        }
    }
}

QList<int> TracesViewModel::selectedRows() const
{
    QList<int> rows;
    for (int i = 0; i < m_traces.size(); ++i) {
        if (m_traces.at(i).selected) {
            rows.append(i);
        }
    }
    return rows;
}

int TracesViewModel::rowOf(const QUuid &uuid) const
{
    for (int i = 0; i < m_traces.size(); ++i) {
        if (m_traces.at(i).source->uuid() == uuid) {
            return i;
        }
    }
    return -1;
}

void TracesViewModel::selectUuid(const QUuid &uuid)
{
    select(rowOf(uuid));
}

// --- per-trace commands

void TracesViewModel::rename(int row, const QString &name)
{
    const auto trimmed = name.trimmed();
    if (!valid(row) || trimmed.isEmpty() || trimmed == m_traces.at(row).source->name()) {
        return;
    }
    const QUuid uuid = uuidAt(row);
    recordEdit({uuid}, tr("Rename %1").arg(quotedName(uuid)), {}, [&]() {
        m_traces.at(row).source->setName(trimmed);   // nameChanged updates the row
    });
    emit edited();
}

void TracesViewModel::setVisible(int row, bool visible)
{
    if (!valid(row)) {
        return;
    }
    const QUuid uuid = uuidAt(row);
    recordEdit({uuid}, (visible ? tr("Show %1") : tr("Hide %1")).arg(quotedName(uuid)), {}, [&]() {
        setVisibleRow(row, visible);
    });
}

void TracesViewModel::setVisibleRow(int row, bool visible)
{
    auto &trace = m_traces[row];
    if (trace.kind != Live && trace.source->active() != visible) {
        // A snapshot's or computed trace's `active` is its visibility in
        // .osm files, and a computed trace calculates only while active.
        trace.source->setActive(visible);
    }
    if (trace.visible == visible) {
        return;
    }
    trace.visible = visible;
    const bool deselect = !visible && !m_showHidden && trace.selected;
    if (deselect) {
        trace.selected = false;
        if (m_currentRow == row) {
            m_currentRow = firstSelected();
        }
    }
    rowChanged(row, {VisibleRole, ListedRole, AccessibleRole});
    syncChart(row);
    emit visibilityChanged();
    emit chartTracesChanged();
    emit edited();
    if (deselect) {
        selectionUpdated();
    }
}

void TracesViewModel::setSlot(int row, int slot)
{
    if (!valid(row) || slot < 0 || slot >= AppearanceViewModel::SLOTS) {
        return;
    }
    const QUuid uuid = uuidAt(row);
    recordEdit({uuid}, tr("Change colour of %1").arg(quotedName(uuid)), {}, [&]() {
        m_traces[row].slot = slot;
        applySlotColor(m_traces[row]);
    });
    rowChanged(row, {SlotRole});
    emit edited();
}

void TracesViewModel::setCustomColor(int row, const QColor &color)
{
    if (!valid(row) || !color.isValid()) {
        return;
    }
    const int slot = AppearanceViewModel::slotOf(color);
    if (slot >= 0) {
        setSlot(row, slot);
        return;
    }
    const QUuid uuid = uuidAt(row);
    recordEdit({uuid}, tr("Change colour of %1").arg(quotedName(uuid)), {}, [&]() {
        m_traces[row].slot = -1;
        m_traces.at(row).source->setColor(color);
    });
    rowChanged(row, {SlotRole});
    emit edited();
}

void TracesViewModel::setPaused(int row, bool paused)
{
    auto *measurement = this->measurement(row);
    if (!measurement || m_traces.at(row).paused == paused) {
        return;
    }
    m_traces[row].paused = paused;
    if (paused) {
        measurement->setActive(false);
    } else if (m_running) {
        measurement->setActive(true);
    }
    rowChanged(row, {PausedRole, MeasuringRole, AccessibleRole});
    updateMeasuring();
    emit edited();
}

bool TracesViewModel::moveUp(int row)
{
    const int target = neighbourInSection(row, -1);
    return target >= 0 && move(row, target);
}

bool TracesViewModel::moveDown(int row)
{
    const int target = neighbourInSection(row, +1);
    return target >= 0 && move(row, target);
}

bool TracesViewModel::move(int from, int to)
{
    if (!recording()) {
        return moveRow(from, to);
    }
    const auto before = order();
    const QString text = tr("Move %1").arg(quotedName(uuidAt(from)));
    if (!moveRow(from, to)) {
        return false;
    }
    m_undo->push(new OrderStep(*this, text, before, order()));
    return true;
}

bool TracesViewModel::moveRow(int from, int to)
{
    if (!valid(from) || !valid(to) || from == to || m_traces.at(from).live != m_traces.at(to).live) {
        return false;
    }
    if (!beginMoveRows({}, from, from, {}, to > from ? to + 1 : to)) {
        return false;
    }
    m_traces.move(from, to);
    endMoveRows();

    auto shifted = [from, to](int row) {
        if (row == from) {
            return to;
        }
        if (from < to && row > from && row <= to) {
            return row - 1;
        }
        if (to < from && row >= to && row < from) {
            return row + 1;
        }
        return row;
    };
    m_currentRow = valid(m_currentRow) ? shifted(m_currentRow) : -1;
    if (m_hovered >= 0) {
        m_hovered = shifted(m_hovered);
    }
    m_current->setTrace(m_currentRow);
    emit chartTracesChanged();
    emit selectionChanged();
    emit edited();
    return true;
}

int TracesViewModel::duplicate(int row)
{
    if (!valid(row) || !m_traces.at(row).source->cloneable()) {
        return -1;
    }
    const auto &original = m_traces.at(row);
    auto copy = original.source->clone();
    if (!copy) {
        return -1;
    }
    copy->setName(uniqueName(original.source->name()));
    const bool rtaOnly = original.rtaOnly;
    const QString text = tr("Duplicate %1").arg(quotedName(original.source->uuid()));
    m_assignSlot = true;
    m_sources->appendItem(copy, false);
    m_assignSlot = false;
    const int newRow = rowOf(copy->uuid());
    if (newRow >= 0) {
        m_traces[newRow].rtaOnly = rtaOnly;
        if (m_traces.at(newRow).kind == Live) {
            copy->setActive(m_running);
        }
        rowChanged(newRow);
        select(newRow);
        emit chartTracesChanged();
        recordAdded(text, {copy->uuid()});
    }
    return newRow;
}

QList<QUuid> TracesViewModel::withDependents(const QList<int> &rows) const
{
    QList<QUuid> uuids;
    for (int row : rows) {
        if (valid(row)) {
            uuids.append(m_traces.at(row).source->uuid());
        }
    }
    // Computed traces that read a trace being removed, and those that read
    // them, and so on.
    bool grown = true;
    while (grown) {
        grown = false;
        for (const auto &trace : m_traces) {
            auto *computed = qobject_cast<Union *>(trace.source.get());
            if (!computed || uuids.contains(trace.source->uuid())) {
                continue;
            }
            for (const auto &input : computed->sources()) {
                if (input && uuids.contains(input->uuid())) {
                    uuids.append(trace.source->uuid());
                    grown = true;
                    break;
                }
            }
        }
    }
    return uuids;
}

QStringList TracesViewModel::dependentsOf(const QList<int> &rows) const
{
    const auto all = withDependents(rows);
    QStringList names;
    for (qsizetype i = 0; i < all.size(); ++i) {
        const int row = rowOf(all.at(i));
        if (!rows.contains(row)) {
            names.append(m_traces.at(row).source->name());
        }
    }
    return names;
}

QString TracesViewModel::deleteQuestion(const QList<int> &rows) const
{
    const auto dependents = dependentsOf(rows);
    if (dependents.isEmpty()) {
        return {};
    }
    QList<int> listed;
    for (int row : rows) {
        if (valid(row)) {
            listed << row;
        }
    }
    if (dependents.size() == 1 && listed.size() == 1) {
        return tr("%1 uses %2. Delete both?").arg(dependents.first(), m_traces.at(listed.first()).source->name());
    }
    const QString names = QLocale().createSeparatedList(dependents);
    return dependents.size() == 1 ? tr("%1 uses the traces you are deleting. Delete it too?").arg(names)
                                  : tr("%1 use the traces you are deleting. Delete them too?").arg(names);
}

void TracesViewModel::remove(const QList<int> &rows)
{
    // The caller has asked about dependents (§5.6); they go too.
    const auto uuids = withDependents(rows);
    if (uuids.isEmpty()) {
        return;
    }
    if (!recording()) {
        for (const auto &uuid : uuids) {
            m_sources->removeItem(uuid);
        }
        return;
    }
    // The step's first redo takes them out, kept for undo.
    const QString text = uuids.size() == 1 ? tr("Delete %1").arg(quotedName(uuids.first()))
                                           : tr("Delete %1 traces").arg(uuids.size());
    m_undo->push(new PresenceStep(*this, text, uuids, false));
}

void TracesViewModel::removeSelected()
{
    remove(selectedRows());
}

void TracesViewModel::hideSelected()
{
    QList<QUuid> uuids;
    for (int row : selectedRows()) {
        uuids.append(uuidAt(row));
    }
    if (uuids.isEmpty()) {
        return;
    }
    const QString text = uuids.size() == 1 ? tr("Hide %1").arg(quotedName(uuids.first()))
                                           : tr("Hide %1 traces").arg(uuids.size());
    recordEdit(uuids, text, {}, [&]() {
        for (const auto &uuid : std::as_const(uuids)) {
            setVisible(rowOf(uuid), false);
        }
    });
}

void TracesViewModel::showAll()
{
    recordEdit(order(), tr("Show all traces"), {}, [&]() {
        for (int row = 0; row < m_traces.size(); ++row) {
            setVisible(row, true);
        }
    });
}

int TracesViewModel::storeSnapshot(int row)
{
    if (!valid(row)) {
        return -1;
    }
    const auto source = m_traces.at(row).source;
    const auto kind = m_traces.at(row).kind;
    if (kind != Live && kind != Average && kind != Difference) {
        return -1;
    }
    auto snapshot = source->store();
    if (!snapshot) {
        return -1;
    }
    snapshot->setActive(true);
    // D46: the settings go to the read-only "Measured with" block, and
    // Notes start empty for the user's own words.
    QString measuredWith;
    if (auto *measurement = qobject_cast<Measurement *>(source.get())) {
        measuredWith = MeasurementSettingsViewModel::summary(*measurement);
    } else {
        measuredWith = QLocale().toString(QDateTime::currentDateTime(), QLocale::ShortFormat) + QStringLiteral(" · ")
                       + tr("from %1").arg(source->name());
    }
    if (auto *stored = qobject_cast<Stored *>(snapshot.get())) {
        stored->setNotes({});
    }
    m_slotFrom = source->uuid();
    m_sources->appendItem(snapshot, false);
    m_slotFrom = {};
    const int newRow = rowOf(snapshot->uuid());
    if (newRow >= 0) {
        m_traces[newRow].measuredWith = measuredWith;
        if (newRow == m_currentRow) {
            m_current->setTrace(newRow);
        }
        recordAdded(tr("Store snapshot of %1").arg(quotedName(source->uuid())), {snapshot->uuid()});
        emit snapshotStored(newRow, snapshot->name());
    }
    return newRow;
}

int TracesViewModel::storeSnapshots(const QList<QUuid> &live)
{
    // One step for them all.
    QList<QUuid> stored;
    ++m_recordDepth;
    for (const auto &uuid : live) {
        const int row = storeSnapshot(rowOf(uuid));
        if (row >= 0) {
            stored.append(uuidAt(row));
        }
    }
    --m_recordDepth;
    if (stored.size() == 1) {
        recordAdded(tr("Store snapshot of %1").arg(quotedName(live.first())), stored);
    } else {
        recordAdded(tr("Store %1 snapshots").arg(stored.size()), stored);
    }
    return static_cast<int>(stored.size());
}

int TracesViewModel::storeSelectedOrAll()
{
    QList<QUuid> live;
    for (const auto &trace : std::as_const(m_traces)) {
        if (trace.kind == Live && trace.selected) {
            live.append(trace.source->uuid());
        }
    }
    if (live.isEmpty()) {
        return storeAllLive();
    }
    return storeSnapshots(live);
}

int TracesViewModel::storeAllLive()
{
    QList<QUuid> live;
    for (const auto &trace : std::as_const(m_traces)) {
        if (trace.kind == Live) {
            live.append(trace.source->uuid());
        }
    }
    return storeSnapshots(live);
}

int TracesViewModel::averageSelected()
{
    QList<Shared::Source> inputs;
    for (const auto &trace : std::as_const(m_traces)) {
        if (trace.selected && trace.kind != Other) {
            inputs.append(trace.source);
        }
    }
    if (inputs.size() < 2) {
        return -1;
    }
    // OSM's Union "Average" with its defaults (vector type, D45).
    auto average = std::make_shared<Union>();
    average->setAutoName(false);
    average->setName(uniqueName(tr("Average 1")));
    average->setOperation(Union::Avg);
    average->setCount(static_cast<int>(inputs.size()));
    for (qsizetype i = 0; i < inputs.size(); ++i) {
        average->setSource(static_cast<int>(i), inputs.at(i));
    }
    average->setActive(true);

    m_assignSlot = true;
    m_sources->appendItem(Shared::Source{average}, false);
    m_assignSlot = false;
    const int row = rowOf(average->uuid());
    select(row);
    recordAdded(tr("Add %1").arg(quotedName(average->uuid())), {average->uuid()});
    return row;
}

int TracesViewModel::addFromFile(const QJsonObject &root)
{
    auto data = root.value(QStringLiteral("data")).toObject();
    Shared::Source source;
    switch (OsmFile::shapeOf(root)) {
    case OsmFile::Shape::Snapshot:
        source = Shared::Source{std::make_shared<Stored>()};
        break;
    case OsmFile::Shape::Equalizer:
        source = Shared::Source{std::make_shared<Source::Equalizer>()};
        break;
    case OsmFile::Shape::Session:
    case OsmFile::Shape::None:
        return -1;
    }
    if (data.isEmpty()) {
        return -1;
    }
    // the same file twice, or a snapshot the session holds already
    const auto uuid = QUuid::fromString(data.value(QStringLiteral("uuid")).toString());
    if (!uuid.isNull() && m_sources->getByUUid(uuid)) {
        data[QStringLiteral("uuid")] = QUuid::createUuid().toString();
    }
    source->fromJSON(data, m_sources.get());
    m_sources->appendItem(source, false);
    const int row = rowOf(source->uuid());
    select(row);
    recordAdded(tr("Add %1").arg(quotedName(source->uuid())), {source->uuid()});
    return row;
}

int TracesViewModel::addImported(const Shared::Source &source)
{
    if (!source) {
        return -1;
    }
    // a snapshot with no measurement to take its colour from (D70)
    m_assignSlot = m_slotOfAll = true;
    m_sources->appendItem(source, false);
    m_assignSlot = m_slotOfAll = false;
    const int row = rowOf(source->uuid());
    select(row);
    recordAdded(tr("Add %1").arg(quotedName(source->uuid())), {source->uuid()});
    return row;
}

int TracesViewModel::addDifference(const QUuid &a, const QUuid &b)
{
    const auto first = source(rowOf(a)), second = source(rowOf(b));
    if (!first || !second || a == b) {
        return -1;
    }
    // The operation Compare's plot uses (D66): Subtract in the dB type.
    auto difference = std::make_shared<Union>();
    difference->setAutoName(false);
    difference->setName(uniqueName(tr("Difference 1")));
    difference->setOperation(Union::Subtract);
    difference->setType(Union::dB);
    difference->setCount(2);
    difference->setSource(0, first);
    difference->setSource(1, second);
    difference->setActive(true);

    m_assignSlot = true;
    m_sources->appendItem(Shared::Source{difference}, false);
    m_assignSlot = false;
    const int row = rowOf(difference->uuid());
    select(row);
    recordAdded(tr("Add %1").arg(quotedName(difference->uuid())), {difference->uuid()});
    return row;
}

void TracesViewModel::setCompare(const QUuid &a, const QUuid &b, const QUuid &hidden)
{
    if (a == m_compareA && b == m_compareB && hidden == m_compareHidden) {
        return;
    }
    m_compareA = a;
    m_compareB = b;
    m_compareHidden = hidden;
    syncCharts();
}

int TracesViewModel::creationOrder(int row) const
{
    return valid(row) ? m_sources->indexOf(m_traces.at(row).source) : -1;
}

QString TracesViewModel::findDelay(int row)
{
    const QString noPeak =
        tr("Couldn't find a clear delay. Make sure the test signal is playing and the mic hears it.");
    auto *measurement = this->measurement(row);
    if (!measurement) {
        return noPeak;
    }
    if (m_traces.at(row).rtaOnly) {
        return tr("Find delay needs a reference input. This measurement has none (RTA only).");
    }
    if (!measurement->active()) {
        return noPeak;
    }
    const int previous = measurement->delay();
    const QUuid uuid = measurement->uuid();
    recordEdit({uuid}, tr("Find delay"), {}, [&]() {
        measurement->setDelay(static_cast<int>(measurement->estimated()));
    });
    emit edited();
    // The step, while it is the last one, so that putting the old delay
    // back can drop it.
    const QUndoCommand *step = m_undo ? m_undo->top() : nullptr;
    const int stepIndex = m_undo ? m_undo->index() : -1;
    const int stepCount = m_undo ? m_undo->count() : -1;

    QTimer::singleShot(FIND_DELAY_CHECK, this, [this, uuid, previous, noPeak, step, stepIndex, stepCount]() {
        const int row = rowOf(uuid);
        auto *measurement = this->measurement(row);
        if (!measurement) {
            return;
        }
        const float coherence = meanCoherence(row);
        if (std::isnan(coherence) || coherence < Analysis::QUALITY_FAIR) {
            measurement->setDelay(previous);
            if (m_undo && step && m_undo->top() == step && m_undo->index() == stepIndex
                    && m_undo->count() == stepCount) {
                // An obsolete step is dropped without being undone.
                const_cast<QUndoCommand *>(step)->setObsolete(true);
                m_undo->undo();
            }
            emit delayNotFound(uuid, noPeak);
        } else {
            emit delayFound(uuid);
        }
    });
    return {};
}

void TracesViewModel::resetAverages()
{
    for (const auto &trace : std::as_const(m_traces)) {
        if (auto *measurement = qobject_cast<Measurement *>(trace.source.get())) {
            measurement->resetAverage();
        }
    }
}

int TracesViewModel::resetTransferFunctionAverages()
{
    int count = 0;
    for (const auto &trace : std::as_const(m_traces)) {
        auto *measurement = qobject_cast<Measurement *>(trace.source.get());
        if (measurement && trace.kind == Live && !trace.paused && !trace.rtaOnly && measurement->active()) {
            measurement->resetAverage();
            ++count;
        }
    }
    return count;
}

void TracesViewModel::resetAverage(int row)
{
    if (auto *measurement = this->measurement(row)) {
        measurement->resetAverage();
    }
}

void TracesViewModel::startAll()
{
    bool any = false;
    for (const auto &trace : std::as_const(m_traces)) {
        if (trace.kind == Live) {
            any = true;
            if (!trace.paused) {
                trace.source->setActive(true);
            }
        }
    }
    m_running = any;
    updateMeasuring();
    allRowsChanged({MeasuringRole});
}

void TracesViewModel::stopAll()
{
    m_running = false;
    for (const auto &trace : std::as_const(m_traces)) {
        if (trace.kind == Live) {
            trace.source->setActive(false);
        }
    }
    updateMeasuring();
    allRowsChanged({MeasuringRole});
}

int TracesViewModel::newMeasurement()
{
    MeasurementConfig config;
    const Measurement *like = valid(m_currentRow) ? measurement(m_currentRow) : nullptr;
    for (int row = 0; !like && row < m_traces.size(); ++row) {
        like = measurement(row);
    }
    if (like) {
        const int row = rowOf(like->uuid());
        config.deviceId = like->deviceId();
        config.micChannel = like->dataChanel();
        const int inputs = static_cast<int>(m_inputs.inputChannels(config.deviceId).size());
        config.referenceChannel = m_traces.at(row).rtaOnly ? MeasurementConfig::NO_REFERENCE
                                  : static_cast<int>(like->referenceChanel()) >= inputs
                                      ? MeasurementConfig::INTERNAL_REFERENCE
                                      : static_cast<int>(like->referenceChanel());
        config.delay = like->delay();
    } else if (m_inputs.rowCount() > 0) {
        config.deviceId = m_inputs.idAt(0);
        const auto inputs = m_inputs.inputChannels(config.deviceId).size();
        config.micChannel = 0;
        config.referenceChannel = inputs > 1 ? 1 : MeasurementConfig::INTERNAL_REFERENCE;
    }
    const int row = addMeasurement(config);
    select(row);
    if (row >= 0) {
        recordAdded(tr("Add %1").arg(quotedName(uuidAt(row))), {uuidAt(row)});
    }
    return row;
}

int TracesViewModel::addMeasurement(const MeasurementConfig &config)
{
    m_assignSlot = true;
    const auto source = m_sources->addMeasurement();
    m_assignSlot = false;
    auto *measurement = qobject_cast<Measurement *>(source.get());
    if (!measurement) {
        return -1;
    }
    measurement->setName(config.name.isEmpty() ? uniqueName(tr("Measurement 1")) : config.name);
    if (!config.deviceId.isEmpty()) {
        measurement->setDeviceId(config.deviceId);
    }
    measurement->setDataChanel(config.micChannel);
    const int inputs = static_cast<int>(m_inputs.inputChannels(measurement->deviceId()).size());
    if (config.referenceChannel >= 0) {
        measurement->setReferenceChanel(static_cast<unsigned int>(config.referenceChannel));
    } else {
        // A channel past the last input is the generator's own signal
        // (Measurement's "Loop"). An RTA-only measurement keeps it too: its
        // transfer function is never shown.
        measurement->setReferenceChanel(static_cast<unsigned int>(std::max(inputs, 0)));
    }
    measurement->setDelay(config.delay);

    const int row = rowOf(measurement->uuid());
    if (row >= 0) {
        setRtaOnly(row, config.referenceChannel == MeasurementConfig::NO_REFERENCE);
        // The engine starts a new measurement; here it follows Start and
        // Stop, as a duplicate does.
        measurement->setActive(m_running);
        rowChanged(row);
    }
    return row;
}

Shared::Source TracesViewModel::source(int row) const
{
    return valid(row) ? m_traces.at(row).source : Shared::Source{};
}

Measurement *TracesViewModel::measurement(int row) const
{
    return valid(row) ? qobject_cast<Measurement *>(m_traces.at(row).source.get()) : nullptr;
}

TracesViewModel::Kind TracesViewModel::kind(int row) const
{
    return valid(row) ? m_traces.at(row).kind : Other;
}

bool TracesViewModel::isRtaOnly(int row) const
{
    return valid(row) && m_traces.at(row).rtaOnly;
}

void TracesViewModel::setRtaOnly(int row, bool rtaOnly)
{
    if (!valid(row) || m_traces.at(row).kind != Live || m_traces.at(row).rtaOnly == rtaOnly) {
        return;
    }
    m_traces[row].rtaOnly = rtaOnly;
    rowChanged(row, {RtaOnlyRole, QualityRole, QualityPercentRole, AccessibleRole});
    emit chartTracesChanged();
    emit qualityChanged();
    emit edited();
    if (row == m_currentRow) {
        m_current->setTrace(row);
    }
}

QString TracesViewModel::measuredWith(int row) const
{
    return valid(row) ? m_traces.at(row).measuredWith : QString{};
}

QString TracesViewModel::calibrationFile(int row) const
{
    return valid(row) ? m_traces.at(row).calibrationFile : QString{};
}

void TracesViewModel::setCalibrationFile(const QUuid &uuid, const QString &path)
{
    const int row = rowOf(uuid);
    if (valid(row)) {
        m_traces[row].calibrationFile = path;
    }
}

float TracesViewModel::meanCoherence(int row) const
{
    if (!valid(row)) {
        return std::numeric_limits<float>::quiet_NaN();
    }
    const auto &source = m_traces.at(row).source;
    source->lock();
    const float coherence = Analysis::meanCoherence(source, m_bands);
    source->unlock();
    return coherence;
}

void TracesViewModel::updateQuality()
{
    bool changed = false;
    for (int row = 0; row < m_traces.size(); ++row) {
        auto &trace = m_traces[row];
        if (trace.kind == Other || trace.rtaOnly) {
            continue;
        }
        // Snapshots do not change; a stopped measurement keeps its last
        // value, and one that never ran has none.
        if ((trace.kind == Snapshot && !std::isnan(trace.coherence))
                || (trace.kind == Live && !trace.source->active())) {
            continue;
        }
        const float coherence = meanCoherence(row);
        const bool same = percent(coherence) == percent(trace.coherence);
        trace.coherence = coherence;
        if (!same) {
            rowChanged(row, {QualityRole, QualityPercentRole, AccessibleRole});
            changed = true;
        }
    }
    if (changed) {
        emit qualityChanged();
    }
}

QStringList TracesViewModel::liveDevices() const
{
    QStringList devices;
    for (int row = 0; row < m_traces.size(); ++row) {
        if (auto *measurement = this->measurement(row)) {
            if (!devices.contains(measurement->deviceId())) {
                devices.append(measurement->deviceId());
            }
        }
    }
    return devices;
}

QList<int> TracesViewModel::liveChannels(const QString &deviceId) const
{
    const int inputs = static_cast<int>(m_inputs.inputChannels(deviceId).size());
    QList<int> channels;
    auto add = [&channels, inputs](int channel) {
        if (channel >= 0 && channel < inputs && !channels.contains(channel)) {
            channels.append(channel);
        }
    };
    for (int row = 0; row < m_traces.size(); ++row) {
        auto *measurement = this->measurement(row);
        if (!measurement || measurement->deviceId() != deviceId) {
            continue;
        }
        add(static_cast<int>(measurement->dataChanel()));
        if (!m_traces.at(row).rtaOnly) {
            add(static_cast<int>(measurement->referenceChanel()));
        }
    }
    std::sort(channels.begin(), channels.end());
    return channels;
}

// --- undo (§14)

void TracesViewModel::setUndo(UndoViewModel *undo)
{
    m_undo = undo;
}

UndoViewModel *TracesViewModel::undo() const
{
    return m_undo;
}

QUuid TracesViewModel::uuidAt(int row) const
{
    return valid(row) ? m_traces.at(row).source->uuid() : QUuid{};
}

QString TracesViewModel::quotedName(const QUuid &uuid) const
{
    const int row = rowOf(uuid);
    return tr("'%1'").arg(valid(row) ? m_traces.at(row).source->name() : QString{});
}

bool TracesViewModel::TraceState::operator==(const TraceState &other) const
{
    return uuid == other.uuid && values == other.values;
}

void TracesViewModel::keepChanged(TraceState &before, TraceState &after)
{
    const auto keys = before.values.keys();
    for (const auto &key : keys) {
        if (after.values.contains(key) && after.values.value(key) == before.values.value(key)) {
            before.values.remove(key);
            after.values.remove(key);
        }
    }
}

void TracesViewModel::join(TraceState &before, TraceState &after, const TraceState &nextBefore,
                           const TraceState &nextAfter)
{
    for (auto it = nextAfter.values.cbegin(); it != nextAfter.values.cend(); ++it) {
        if (!before.values.contains(it.key())) {
            before.values.insert(it.key(), nextBefore.values.value(it.key()));
        }
        after.values.insert(it.key(), it.value());
    }
    keepChanged(before, after);
}

TracesViewModel::TraceState TracesViewModel::traceState(const QUuid &uuid) const
{
    TraceState state;
    state.uuid = uuid;
    const int row = rowOf(uuid);
    if (!valid(row)) {
        return state;
    }
    const auto &trace = m_traces.at(row);
    const QObject *object = trace.source.get();
    const auto *meta = object->metaObject();
    // From Abstract::Source's own properties on: QObject's objectName is
    // not a setting.
    for (int i = QObject::staticMetaObject.propertyCount(); i < meta->propertyCount(); ++i) {
        const auto property = meta->property(i);
        const QByteArray name = property.name();
        if (!property.isWritable() || !property.isStored() || name == "active" || name == "sampleRate") {
            continue;
        }
        state.values.insert(QString::fromLatin1(name), property.read(object));
    }
    if (const auto *measurement = qobject_cast<const Measurement *>(object)) {
        state.values.insert(QStringLiteral("@calibration"), measurement->calibrationJSON());
    }
    state.values.insert(QStringLiteral("@visible"), trace.visible);
    state.values.insert(QStringLiteral("@slot"), trace.slot);
    state.values.insert(QStringLiteral("@rtaOnly"), trace.rtaOnly);
    return state;
}

void TracesViewModel::applyTraceState(const TraceState &state)
{
    const int row = rowOf(state.uuid);
    if (!valid(row)) {
        return;
    }
    const auto current = traceState(state.uuid);
    const auto &values = state.values;
    auto changed = [&values, &current](const QString &key) {
        return values.contains(key) && values.value(key) != current.values.value(key);
    };
    QObject *object = m_traces.at(row).source.get();
    const auto *meta = object->metaObject();
    // The device first: a new device limits the channel numbers to its own.
    QList<QByteArray> names{"deviceId"};
    for (int i = QObject::staticMetaObject.propertyCount(); i < meta->propertyCount(); ++i) {
        const QByteArray name = meta->property(i).name();
        if (name != "deviceId") {
            names.append(name);
        }
    }
    for (const auto &name : std::as_const(names)) {
        const auto key = QString::fromLatin1(name);
        if (changed(key)) {
            object->setProperty(name.constData(), values.value(key));
        }
    }
    auto *measurement = qobject_cast<Measurement *>(object);
    if (measurement && changed(QStringLiteral("@calibration"))) {
        measurement->setCalibrationJSON(values.value(QStringLiteral("@calibration")).toJsonObject());
    }
    if (changed(QStringLiteral("@rtaOnly"))) {
        setRtaOnly(row, values.value(QStringLiteral("@rtaOnly")).toBool());
    }
    if (changed(QStringLiteral("@visible"))) {
        setVisibleRow(row, values.value(QStringLiteral("@visible")).toBool());
    }
    if (changed(QStringLiteral("@slot"))) {
        m_traces[row].slot = values.value(QStringLiteral("@slot")).toInt();
        applySlotColor(m_traces[row]);
        rowChanged(row, {SlotRole});
    }
    if (row == m_currentRow) {
        m_current->setTrace(row);
    }
    emit edited();
}

bool TracesViewModel::recording() const
{
    return m_undo && !m_undo->replaying() && m_recordDepth == 0;
}

void TracesViewModel::recordEdit(const QList<QUuid> &uuids, const QString &text, const QString &mergeKey,
                                 const std::function<void()> &change)
{
    if (!recording()) {
        change();
        return;
    }
    QList<TraceState> before;
    for (const auto &uuid : uuids) {
        before.append(traceState(uuid));
    }
    ++m_recordDepth;
    change();
    --m_recordDepth;
    QList<TraceState> after;
    for (qsizetype i = 0; i < uuids.size(); ++i) {
        after.append(traceState(uuids.at(i)));
        keepChanged(before[i], after[i]);
    }
    if (before != after) {
        m_undo->push(new EditStep(*this, text, mergeKey, m_undo->now(), before, after));
    }
}

void TracesViewModel::recordAdded(const QString &text, const QList<QUuid> &uuids)
{
    if (recording() && !uuids.isEmpty()) {
        m_undo->push(new PresenceStep(*this, text, uuids, true));
    }
}

QList<TracesViewModel::TakenTrace> TracesViewModel::takeTraces(const QList<QUuid> &uuids)
{
    QList<TakenTrace> taken;
    for (const auto &uuid : uuids) {
        const int row = rowOf(uuid);
        if (valid(row)) {
            taken.append({m_traces.at(row).source, row, panelJson(m_traces.at(row))});
        }
    }
    // Put back from the top, each row then exists again.
    std::sort(taken.begin(), taken.end(), [](const auto &a, const auto &b) {
        return a.row < b.row;
    });
    for (const auto &trace : std::as_const(taken)) {
        if (qobject_cast<Measurement *>(trace.source.get())) {
            trace.source->setActive(false);
        }
        m_sources->removeItem(trace.source, false);
    }
    return taken;
}

void TracesViewModel::restoreTraces(const QList<TakenTrace> &traces)
{
    QList<QUuid> restored;
    for (const auto &taken : traces) {
        m_sources->appendItem(taken.source, false);
        int row = rowOf(taken.source->uuid());
        if (!valid(row)) {
            continue;
        }
        applyPanelJson(m_traces[row], taken.panel);
        applySlotColor(m_traces[row]);
        if (valid(taken.row) && taken.row != row && moveRow(row, taken.row)) {
            row = taken.row;
        }
        const auto &trace = m_traces.at(row);
        if (trace.kind == Live) {
            trace.source->setActive(m_running && !trace.paused);
        } else if (trace.source->active() != trace.visible) {
            trace.source->setActive(trace.visible);
        }
        restored.append(taken.source->uuid());
    }
    if (restored.isEmpty()) {
        return;
    }
    // The traces come back selected.
    for (auto &trace : m_traces) {
        trace.selected = restored.contains(trace.source->uuid()) && (trace.visible || m_showHidden);
    }
    m_currentRow = firstSelected();
    syncCharts();
    allRowsChanged({});
    emit visibilityChanged();
    emit chartTracesChanged();
    emit qualityChanged();
    emit edited();
    selectionUpdated();
    updateMeasuring();
}

QList<QUuid> TracesViewModel::order() const
{
    QList<QUuid> uuids;
    for (const auto &trace : m_traces) {
        uuids.append(trace.source->uuid());
    }
    return uuids;
}

void TracesViewModel::setOrder(const QList<QUuid> &order)
{
    for (int i = 0; i < order.size(); ++i) {
        const int from = rowOf(order.at(i));
        if (from >= 0 && from != i) {
            moveRow(from, i);
        }
    }
}

QJsonObject TracesViewModel::panelJson(const Trace &trace) const
{
    return {
        {"visible", trace.visible},
        {"slot", trace.slot},
        {"paused", trace.paused},
        {"rtaOnly", trace.rtaOnly},
        {"selected", trace.selected},
        {"measuredWith", trace.measuredWith},
        {"calibrationFile", trace.calibrationFile},
    };
}

void TracesViewModel::applyPanelJson(Trace &trace, const QJsonObject &item)
{
    trace.paused = item.value("paused").toBool(trace.paused);
    trace.rtaOnly = trace.kind == Live && item.value("rtaOnly").toBool(trace.rtaOnly);
    trace.selected = item.value("selected").toBool(false);
    const int slot = item.value("slot").toInt(trace.slot);
    if (slot >= 0 && slot < AppearanceViewModel::SLOTS) {
        trace.slot = slot;
    }
    trace.visible = item.value("visible").toBool(trace.visible);
    trace.measuredWith = item.value("measuredWith").toString(trace.measuredWith);
    trace.calibrationFile = item.value("calibrationFile").toString(trace.calibrationFile);
}

// --- session

QJsonObject TracesViewModel::toJson() const
{
    QJsonArray traces;
    for (const auto &trace : m_traces) {
        auto item = panelJson(trace);
        item.insert("uuid", trace.source->uuid().toString(QUuid::WithoutBraces));
        traces.append(item);
    }
    return {
        {"traces", traces},
        {"showHidden", m_showHidden},
        {"current", valid(m_currentRow) ? m_traces.at(m_currentRow).source->uuid().toString(QUuid::WithoutBraces)
                                        : QString{}},
    };
}

void TracesViewModel::fromJson(const QJsonObject &object)
{
    const auto list = object.value("traces").toArray();
    beginResetModel();
    // The saved order, within each section; traces the object does not
    // name keep their place after the named ones.
    QList<Trace> ordered;
    for (const auto &value : list) {
        const auto item = value.toObject();
        const QUuid uuid(item.value("uuid").toString());
        auto it = std::find_if(m_traces.begin(), m_traces.end(), [&uuid](const auto &trace) {
            return trace.source->uuid() == uuid;
        });
        if (it == m_traces.end()) {
            continue;
        }
        Trace trace = std::move(*it);
        m_traces.erase(it);
        applyPanelJson(trace, item);
        ordered.append(std::move(trace));
    }
    for (auto &trace : m_traces) {
        trace.selected = false;
        ordered.append(std::move(trace));
    }
    std::stable_partition(ordered.begin(), ordered.end(), [](const auto &trace) {
        return trace.live;
    });
    m_traces = std::move(ordered);
    m_showHidden = object.value("showHidden").toBool(false);
    m_currentRow = rowOf(QUuid(object.value("current").toString()));
    m_hovered = -1;
    endResetModel();

    for (int row = 0; row < m_traces.size(); ++row) {
        auto &trace = m_traces[row];
        if (trace.kind != Live && trace.source->active() != trace.visible) {
            trace.source->setActive(trace.visible);
        }
        if (!listed(row)) {
            trace.selected = false;
        }
        applySlotColor(trace);
    }
    if (valid(m_currentRow) && !m_traces.at(m_currentRow).selected) {
        m_currentRow = firstSelected();
    }
    syncCharts();
    emit showHiddenChanged();
    emit countChanged();
    emit visibilityChanged();
    emit chartTracesChanged();
    emit qualityChanged();
    selectionUpdated();
    updateMeasuring();
}

void TracesViewModel::clear()
{
    // History ends with the session (§14); its deleted traces go first.
    if (m_undo) {
        m_undo->clear();
    }
    stopAll();
    QList<QUuid> uuids;
    for (const auto &trace : std::as_const(m_traces)) {
        uuids.append(trace.source->uuid());
    }
    for (const auto &uuid : std::as_const(uuids)) {
        m_sources->removeItem(uuid);
    }
    setGroups({});
    m_showHidden = false;
    emit showHiddenChanged();
}

void TracesViewModel::setGroups(const QList<OsmFile::Group> &groups)
{
    m_groups = groups;
    m_groupPaths.clear();
    for (const auto &group : groups) {
        for (const auto &member : group.members) {
            m_groupPaths.insert(member, OsmFile::groupPath(groups, member));
        }
    }
    if (!m_traces.isEmpty()) {
        emit dataChanged(index(0), index(rowCount() - 1), {GroupRole, AccessibleRole});
    }
}

const QList<OsmFile::Group> &TracesViewModel::groups() const
{
    return m_groups;
}

// --- words

QString TracesViewModel::kindLabel(Kind kind)
{
    switch (kind) {
    case Live:
        return tr("live");
    case Snapshot:
        return tr("snapshot");
    case Average:
        return tr("average");
    case Difference:
        return tr("difference");
    case Other:
        break;
    }
    return tr("trace");
}

QString TracesViewModel::kindLabel(int row) const
{
    if (!valid(row)) {
        return {};
    }
    const auto &trace = m_traces.at(row);
    if (trace.kind != Other) {
        return kindLabel(trace.kind);
    }
    auto *object = trace.source.get();
    if (auto *computed = qobject_cast<Union *>(object)) {
        switch (computed->operation()) {
        case Union::Summation:
            return tr("sum");
        case Union::Min:
            return tr("minimum");
        case Union::Max:
            return tr("maximum");
        case Union::Apply:
            return tr("apply");
        default:
            break;
        }
    }
    if (object->inherits("FilterSource")) {
        return tr("filter");
    }
    if (object->inherits("Source::Equalizer")) {
        return tr("equaliser");
    }
    if (object->inherits("Windowing")) {
        return tr("windowing");
    }
    if (object->inherits("StandardLine")) {
        return tr("standard line");
    }
    if (object->inherits("Source::Group")) {
        return tr("group");
    }
    if (object->inherits("remote::Item")) {
        return tr("remote");
    }
    return kindLabel(Other);
}

QString TracesViewModel::qualityWord(int quality)
{
    switch (quality) {
    case Good:
        return tr("Good");
    case Fair:
        return tr("Fair");
    case Poor:
        return tr("Poor");
    default:
        return {};
    }
}

QString TracesViewModel::uniqueName(const QString &base) const
{
    auto taken = [this](const QString &name) {
        return std::any_of(m_traces.cbegin(), m_traces.cend(), [&name](const auto &trace) {
            return trace.source->name() == name;
        });
    };
    if (!taken(base)) {
        return base;
    }
    // "Average 1" counts on; any other name gets " (2)", " (3)"...
    static const QRegularExpression numbered(QStringLiteral("^(.*\\S) (\\d+)$"));
    const auto match = numbered.match(base);
    for (int n = 2;; ++n) {
        const auto name = match.hasMatch() ? QStringLiteral("%1 %2").arg(match.captured(1)).arg(n)
                                           : QStringLiteral("%1 (%2)").arg(base).arg(n);
        if (!taken(name)) {
            return name;
        }
    }
}

QString TracesViewModel::accessibleText(int row) const
{
    const auto &trace = m_traces.at(row);
    QStringList parts{trace.source->name()};
    const auto group = m_groupPaths.value(trace.source->uuid());
    if (!group.isEmpty()) {
        parts << tr("in group %1").arg(group);
    }
    switch (trace.kind) {
    case Live:
        parts << tr("live measurement");
        break;
    default:
        parts << kindLabel(row);
        break;
    }
    const int q = quality(row);
    if (trace.rtaOnly) {
        parts << tr("RTA only");
    } else if (q != NoQuality) {
        parts << tr("quality %1 %2 percent").arg(qualityWord(q).toLower()).arg(percent(trace.coherence));
    }
    if (trace.paused) {
        parts << tr("paused");
    }
    parts << (trace.visible ? tr("visible") : tr("hidden"));
    return parts.join(QStringLiteral(", "));
}

int TracesViewModel::quality(int row) const
{
    const auto &trace = m_traces.at(row);
    if (trace.kind == Other || trace.rtaOnly) {
        return NoQuality;
    }
    switch (Analysis::quality(trace.coherence)) {
    case Analysis::Quality::Good:
        return Good;
    case Analysis::Quality::Fair:
        return Fair;
    case Analysis::Quality::Poor:
        return Poor;
    case Analysis::Quality::None:
        break;
    }
    return NoQuality;
}

// --- private

void TracesViewModel::onAppended(const Shared::Source &source)
{
    if (source && rowOf(source->uuid()) < 0) {
        insertTrace(source);
    }
}

void TracesViewModel::insertTrace(const Shared::Source &source)
{
    Trace trace;
    trace.source = source;
    trace.kind = kindOf(source);
    trace.live = liveSection(source, trace.kind);
    trace.visible = trace.kind == Live || source->active();

    // Colour slots (§9.2): a new trace takes a free slot, a snapshot its
    // source's, an imported one a slot no trace uses (D70), and a colour
    // from a file the slot it names, if any.
    if (m_assignSlot) {
        trace.slot = freeSlot(m_slotOfAll);
    } else if (!m_slotFrom.isNull()) {
        const int from = rowOf(m_slotFrom);
        trace.slot = from >= 0 ? m_traces.at(from).slot : -1;
        if (trace.slot < 0 && from >= 0) {
            source->setColor(m_traces.at(from).source->color());
        }
    } else if (!source->color().isValid()) {
        trace.slot = freeSlot();
    } else {
        trace.slot = AppearanceViewModel::slotOf(source->color());
    }
    applySlotColor(trace);

    trace.chart = new Charts::ChartTrace(source, this);
    const QUuid uuid = source->uuid();
    auto *object = source.get();
    trace.connections << connect(object, &Abstract::Source::nameChanged, this, [this, uuid]() {
        const int row = rowOf(uuid);
        if (row >= 0) {
            rowChanged(row, {NameRole, AccessibleRole});
            syncChart(row);
        }
    });
    trace.connections << connect(object, &Abstract::Source::colorChanged, this, [this, uuid]() {
        const int row = rowOf(uuid);
        if (row >= 0) {
            rowChanged(row, {ColorRole});
            syncChart(row);
        }
    });
    trace.connections << connect(object, &Abstract::Source::activeChanged, this, [this, uuid]() {
        onActiveChanged(uuid);
    });

    const int row = trace.live ? static_cast<int>(std::count_if(m_traces.cbegin(), m_traces.cend(),
                                                                [](const auto &t) { return t.live; }))
                               : static_cast<int>(m_traces.size());
    beginInsertRows({}, row, row);
    m_traces.insert(row, std::move(trace));
    endInsertRows();
    if (m_currentRow >= row) {
        ++m_currentRow;
    }
    if (m_hovered >= row) {
        ++m_hovered;
    }
    syncChart(row);

    emit countChanged();
    emit visibilityChanged();
    emit chartTracesChanged();
    emit edited();
    if (!valid(m_currentRow) && listed(row)) {
        select(row);
    } else {
        m_current->setTrace(m_currentRow);
    }
    updateMeasuring();
    if (!m_qualityTimer.isActive()) {
        m_qualityTimer.start();
    }
    // A snapshot's badge at once, outside the source list's lock.
    QTimer::singleShot(0, this, &TracesViewModel::updateQuality);
}

void TracesViewModel::onRemoved(const QUuid &uuid)
{
    const int row = rowOf(uuid);
    if (row < 0) {
        return;
    }
    beginRemoveRows({}, row, row);
    Trace trace = m_traces.takeAt(row);
    endRemoveRows();
    for (const auto &connection : std::as_const(trace.connections)) {
        disconnect(connection);
    }
    if (trace.chart) {
        trace.chart->deleteLater();
    }

    if (m_hovered == row) {
        m_hovered = -1;
    } else if (m_hovered > row) {
        --m_hovered;
    }
    if (m_currentRow == row) {
        m_currentRow = firstSelected();
        if (!valid(m_currentRow)) {
            // the next listed row takes over, else the one before, as in
            // a list box
            int next = row;
            while (valid(next) && !listed(next)) {
                ++next;
            }
            if (!valid(next)) {
                next = row - 1;
                while (valid(next) && !listed(next)) {
                    --next;
                }
            }
            if (valid(next)) {
                m_traces[next].selected = true;
                m_currentRow = next;
            }
        }
    } else if (m_currentRow > row) {
        --m_currentRow;
    }
    if (m_traces.isEmpty()) {
        m_qualityTimer.stop();
    }

    emit countChanged();
    emit visibilityChanged();
    emit chartTracesChanged();
    emit qualityChanged();
    emit edited();
    selectionUpdated();
    updateMeasuring();
}

void TracesViewModel::onActiveChanged(const QUuid &uuid)
{
    const int row = rowOf(uuid);
    if (row < 0) {
        return;
    }
    auto &trace = m_traces[row];
    if (trace.kind == Live) {
        rowChanged(row, {MeasuringRole});
        updateMeasuring();
        return;
    }
    const bool active = trace.source->active();
    if (trace.visible != active) {
        trace.visible = active;
        rowChanged(row, {VisibleRole, ListedRole, AccessibleRole});
        syncChart(row);
        emit visibilityChanged();
        emit chartTracesChanged();
    }
}

bool TracesViewModel::liveSection(const Shared::Source &source, Kind kind) const
{
    switch (kind) {
    case Live:
        return true;
    case Snapshot:
        return false;
    case Average:
    case Difference: {
        // LIVE if any input is live, otherwise SNAPSHOTS (§5.6)
        auto *computed = qobject_cast<Union *>(source.get());
        bool anyInput = false;
        for (const auto &input : computed->sources()) {
            if (!input) {
                continue;
            }
            anyInput = true;
            const int row = rowOf(input->uuid());
            if (row >= 0 ? m_traces.at(row).live : kindOf(input) == Live) {
                return true;
            }
        }
        return !anyInput;
    }
    case Other:
        break;
    }
    return true;
}

TracesViewModel::Kind TracesViewModel::kindOf(const Shared::Source &source)
{
    auto *object = source.get();
    if (qobject_cast<Measurement *>(object)) {
        return Live;
    }
    if (qobject_cast<Stored *>(object)) {
        return Snapshot;
    }
    if (auto *computed = qobject_cast<Union *>(object)) {
        switch (computed->operation()) {
        case Union::Avg:
            return Average;
        case Union::Subtract:
        case Union::Diff:
            return Difference;
        default:
            break;
        }
    }
    return Other;
}

int TracesViewModel::freeSlot(bool everyTrace) const
{
    // The lowest slot no trace in LIVE uses (§9.2), or with `everyTrace`
    // no trace at all (an import, D70); with all eight taken, the least
    // used one.
    std::array<int, AppearanceViewModel::SLOTS> uses{};
    for (const auto &trace : m_traces) {
        if ((everyTrace || trace.live) && trace.slot >= 0 && trace.slot < AppearanceViewModel::SLOTS) {
            ++uses[static_cast<std::size_t>(trace.slot)];
        }
    }
    return static_cast<int>(std::distance(uses.cbegin(), std::min_element(uses.cbegin(), uses.cend())));
}

void TracesViewModel::applySlotColor(Trace &trace)
{
    if (trace.slot >= 0) {
        const auto color = m_appearance.slotColor(trace.slot);
        if (trace.source->color() != color) {
            trace.source->setColor(color);
        }
    }
}

void TracesViewModel::syncChart(int row)
{
    if (!valid(row) || !m_traces.at(row).chart) {
        return;
    }
    const auto &trace = m_traces.at(row);
    auto *chart = trace.chart.data();
    QColor color = trace.source->color();
    const QUuid uuid = trace.source->uuid();
    const bool comparing = !m_compareA.isNull() || !m_compareB.isNull();
    if ((m_hovered >= 0 && m_hovered != row) || (comparing && uuid != m_compareA && uuid != m_compareB)) {
        color.setAlphaF(static_cast<float>(DIMMED));
    }
    chart->setName(trace.source->name());
    chart->setColor(color);
    chart->setVisible(trace.visible && (m_compareHidden.isNull() || uuid != m_compareHidden));
    chart->setWidth(trace.selected ? SELECTED_WIDTH : WIDTH);
    chart->setHighlighted(trace.selected);
}

void TracesViewModel::syncCharts()
{
    for (int row = 0; row < m_traces.size(); ++row) {
        syncChart(row);
    }
}

void TracesViewModel::rowChanged(int row, const QList<int> &roles)
{
    if (valid(row)) {
        emit dataChanged(index(row), index(row), roles);
    }
}

void TracesViewModel::allRowsChanged(const QList<int> &roles)
{
    if (!m_traces.isEmpty()) {
        emit dataChanged(index(0), index(static_cast<int>(m_traces.size()) - 1), roles);
    }
}

void TracesViewModel::selectionUpdated()
{
    allRowsChanged({SelectedRole, CurrentRole});
    syncCharts();
    m_current->setTrace(m_currentRow);
    emit selectionChanged();
}

bool TracesViewModel::valid(int row) const
{
    return row >= 0 && row < m_traces.size();
}

bool TracesViewModel::listed(int row) const
{
    return valid(row) && (m_traces.at(row).visible || m_showHidden);
}

int TracesViewModel::firstSelected() const
{
    for (int row = 0; row < m_traces.size(); ++row) {
        if (m_traces.at(row).selected) {
            return row;
        }
    }
    return -1;
}

int TracesViewModel::neighbourInSection(int row, int step) const
{
    if (!valid(row)) {
        return -1;
    }
    for (int other = row + step; valid(other) && m_traces.at(other).live == m_traces.at(row).live; other += step) {
        if (listed(other)) {
            return other;
        }
    }
    return -1;
}

void TracesViewModel::updateMeasuring()
{
    if (m_running) {
        // Measuring lasts while a live measurement runs or is paused.
        m_running = std::any_of(m_traces.cbegin(), m_traces.cend(), [](const auto &trace) {
            return trace.kind == Live && (trace.paused || trace.source->active());
        });
    }
    if (m_measuring != m_running) {
        m_measuring = m_running;
        emit measuringChanged();
    }
}
