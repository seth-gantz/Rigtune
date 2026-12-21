// SPDX-License-Identifier: GPL-3.0-or-later
#include "compareviewmodel.h"

#include "source/union.h"
#include "tracesviewmodel.h"

CompareViewModel::CompareViewModel(TracesViewModel &traces, QObject *parent)
    : QObject(parent), m_traces(traces), m_union(std::make_shared<Union>())
{
    m_union->setAutoName(false);
    m_union->setName(differenceTitle());
    m_union->setOperation(Union::Subtract);
    m_union->setType(Union::dB);
    m_union->setCount(2);
    m_chart = new Charts::ChartTrace(Shared::Source{m_union}, this);
    m_chart->setName(differenceTitle());
    m_chart->setColor(m_color);

    // The candidates follow the traces: added, removed, renamed, moved, or
    // made RTA only.
    connect(&m_traces, &TracesViewModel::countChanged, this, &CompareViewModel::refresh);
    connect(&m_traces, &QAbstractItemModel::dataChanged, this, &CompareViewModel::refresh);
    connect(&m_traces, &QAbstractItemModel::rowsMoved, this, &CompareViewModel::refresh);
    connect(&m_traces, &QAbstractItemModel::modelReset, this, &CompareViewModel::refresh);
    refresh();
}

CompareViewModel::~CompareViewModel()
{
    m_union->setActive(false);
    m_union->destroy();
}

bool CompareViewModel::active() const
{
    return m_active;
}

QStringList CompareViewModel::candidates() const
{
    return m_names;
}

int CompareViewModel::a() const
{
    return indexOf(m_a);
}

void CompareViewModel::setA(int index)
{
    const QUuid uuid = uuidAt(index);
    if (uuid == m_a) {
        return;
    }
    // Choosing B's trace for A swaps them.
    if (uuid == m_b) {
        m_b = m_a;
    }
    m_a = uuid;
    apply();
}

int CompareViewModel::b() const
{
    return indexOf(m_b);
}

void CompareViewModel::setB(int index)
{
    const QUuid uuid = uuidAt(index);
    if (uuid == m_b) {
        return;
    }
    if (uuid == m_a) {
        m_a = m_b;
    }
    m_b = uuid;
    apply();
}

bool CompareViewModel::ready() const
{
    return !m_a.isNull() && !m_b.isNull() && m_a != m_b;
}

QString CompareViewModel::prompt() const
{
    if (ready()) {
        return {};
    }
    if (m_candidates.size() < 2) {
        return tr("Compare needs two traces with a reference: measure, or store a snapshot.");
    }
    return tr("Choose the two traces to compare: A, the one after a change, and B, the one before.");
}

int CompareViewModel::show() const
{
    return m_show;
}

void CompareViewModel::setShow(int show)
{
    if (show < Both || show > After || show == m_show) {
        return;
    }
    m_show = show;
    apply();
}

QStringList CompareViewModel::showNames() const
{
    return {tr("Both"), tr("Before"), tr("After")};
}

bool CompareViewModel::showDifference() const
{
    return m_showDifference;
}

void CompareViewModel::setShowDifference(bool show)
{
    if (show == m_showDifference) {
        return;
    }
    m_showDifference = show;
    apply();
}

QList<Charts::ChartTrace *> CompareViewModel::differenceTraces() const
{
    if (m_active && ready() && m_showDifference) {
        return {m_chart};
    }
    return {};
}

QColor CompareViewModel::differenceColor() const
{
    return m_color;
}

void CompareViewModel::setDifferenceColor(const QColor &color)
{
    if (color == m_color) {
        return;
    }
    m_color = color;
    m_chart->setColor(color);
    emit differenceColorChanged();
}

QString CompareViewModel::differenceTitle() const
{
    return tr("Difference A \u2212 B");
}

void CompareViewModel::start()
{
    QList<int> rows;
    for (int row : m_traces.selectedRows()) {
        if (indexOf(m_traces.uuidAt(row)) >= 0) {
            rows.append(row);
        }
    }
    m_a = {};
    m_b = {};
    if (rows.size() == 2) {
        // A is the live one; of two live ones or two snapshots, the newer.
        const int first = rows.at(0), second = rows.at(1);
        const bool firstLive = m_traces.data(m_traces.index(first), TracesViewModel::SectionRole) == "live";
        const bool secondLive = m_traces.data(m_traces.index(second), TracesViewModel::SectionRole) == "live";
        bool firstIsA = m_traces.creationOrder(first) > m_traces.creationOrder(second);
        if (firstLive != secondLive) {
            firstIsA = firstLive;
        }
        m_a = m_traces.uuidAt(firstIsA ? first : second);
        m_b = m_traces.uuidAt(firstIsA ? second : first);
    }
    m_show = Both;
    if (!m_active) {
        m_active = true;
        emit activeChanged();
    }
    apply();
}

void CompareViewModel::swap()
{
    std::swap(m_a, m_b);
    apply();
}

void CompareViewModel::cycleShow()
{
    setShow((m_show + 1) % 3);
}

void CompareViewModel::done()
{
    if (!m_active) {
        return;
    }
    m_active = false;
    emit activeChanged();
    apply();
}

int CompareViewModel::keepDifference()
{
    if (!m_active || !ready()) {
        return -1;
    }
    return m_traces.addDifference(m_a, m_b);
}

QUuid CompareViewModel::aUuid() const
{
    return m_a;
}

QUuid CompareViewModel::bUuid() const
{
    return m_b;
}

const Union *CompareViewModel::difference() const
{
    return m_union.get();
}

void CompareViewModel::refresh()
{
    QList<QUuid> uuids;
    QStringList names;
    for (int row = 0; row < m_traces.rowCount(); ++row) {
        const auto kind = m_traces.kind(row);
        if (kind == TracesViewModel::Other || (kind == TracesViewModel::Live && m_traces.isRtaOnly(row))) {
            continue;
        }
        const QString name = m_traces.data(m_traces.index(row), TracesViewModel::NameRole).toString();
        uuids.append(m_traces.uuidAt(row));
        names.append(kind == TracesViewModel::Live ? tr("%1 \u2014 live").arg(name) : name);
    }
    const bool same = uuids == m_candidates && names == m_names;
    m_candidates = uuids;
    m_names = names;
    // A trace that went (deleted, or made RTA only) leaves its place empty.
    const bool lost = (!m_a.isNull() && !m_candidates.contains(m_a)) || (!m_b.isNull() && !m_candidates.contains(m_b));
    if (!m_a.isNull() && !m_candidates.contains(m_a)) {
        m_a = {};
    }
    if (!m_b.isNull() && !m_candidates.contains(m_b)) {
        m_b = {};
    }
    if (lost) {
        apply();
    } else if (!same) {
        emit changed();
    }
}

void CompareViewModel::apply()
{
    const bool comparing = m_active && ready();
    const QUuid hidden = !comparing ? QUuid{} : m_show == Before ? m_a : m_show == After ? m_b : QUuid{};
    m_traces.setCompare(m_active ? m_a : QUuid{}, m_active ? m_b : QUuid{}, hidden);

    const bool calculate = comparing && m_showDifference;
    if (!calculate) {
        m_union->setActive(false);
    }
    m_union->setSource(0, comparing ? m_traces.source(m_traces.rowOf(m_a)) : Shared::Source{});
    m_union->setSource(1, comparing ? m_traces.source(m_traces.rowOf(m_b)) : Shared::Source{});
    if (calculate) {
        m_union->setActive(true);
    }
    emit changed();
}

int CompareViewModel::indexOf(const QUuid &uuid) const
{
    return uuid.isNull() ? -1 : static_cast<int>(m_candidates.indexOf(uuid));
}

QUuid CompareViewModel::uuidAt(int index) const
{
    return index >= 0 && index < m_candidates.size() ? m_candidates.at(index) : QUuid{};
}
