// SPDX-License-Identifier: GPL-3.0-or-later
#include "undoviewmodel.h"

MergingStep::MergingStep(const QString &text, const QString &key, qint64 time)
    : QUndoCommand(text), m_key(key), m_time(time)
{
}

int MergingStep::id() const
{
    return m_key.isEmpty() ? -1 : 1;
}

bool MergingStep::mergeWith(const QUndoCommand *other)
{
    const auto *next = dynamic_cast<const MergingStep *>(other);
    if (!next || m_sealed || next->m_key != m_key || next->m_time - m_time > MERGE_MS || !absorb(*next)) {
        return false;
    }
    // The window runs from the last change, so a long drag stays one step.
    m_time = next->m_time;
    setObsolete(empty());
    return true;
}

void MergingStep::seal()
{
    m_sealed = true;
}

UndoViewModel::UndoViewModel(QObject *parent)
    : QObject(parent)
{
    m_elapsed.start();
    connect(&m_stack, &QUndoStack::indexChanged, this, &UndoViewModel::changed);
    connect(&m_stack, &QUndoStack::undoTextChanged, this, &UndoViewModel::changed);
    connect(&m_stack, &QUndoStack::redoTextChanged, this, &UndoViewModel::changed);
}

UndoViewModel::~UndoViewModel()
{
    // Steps may hold deleted traces, which the owner wants gone before
    // the engine.
    m_stack.clear();
}

bool UndoViewModel::canUndo() const
{
    return m_stack.canUndo();
}

bool UndoViewModel::canRedo() const
{
    return m_stack.canRedo();
}

QString UndoViewModel::undoText() const
{
    return m_stack.canUndo() ? tr("Undo %1").arg(m_stack.undoText()) : tr("Undo");
}

QString UndoViewModel::redoText() const
{
    return m_stack.canRedo() ? tr("Redo %1").arg(m_stack.redoText()) : tr("Redo");
}

void UndoViewModel::undo()
{
    endMerge();
    ++m_replaying;
    m_stack.undo();
    --m_replaying;
}

void UndoViewModel::redo()
{
    ++m_replaying;
    m_stack.redo();
    --m_replaying;
}

void UndoViewModel::endMerge()
{
    if (auto *step = dynamic_cast<MergingStep *>(const_cast<QUndoCommand *>(top()))) {
        step->seal();
    }
}

void UndoViewModel::push(QUndoCommand *step)
{
    ++m_replaying;
    m_stack.push(step);
    --m_replaying;
}

void UndoViewModel::beginMacro(const QString &text)
{
    m_stack.beginMacro(text);
}

void UndoViewModel::endMacro()
{
    m_stack.endMacro();
}

void UndoViewModel::clear()
{
    m_stack.clear();
    emit changed();
}

bool UndoViewModel::replaying() const
{
    return m_replaying > 0;
}

int UndoViewModel::count() const
{
    return m_stack.count();
}

int UndoViewModel::index() const
{
    return m_stack.index();
}

QString UndoViewModel::text(int index) const
{
    return m_stack.text(index);
}

const QUndoCommand *UndoViewModel::top() const
{
    return m_stack.index() > 0 ? m_stack.command(m_stack.index() - 1) : nullptr;
}

qint64 UndoViewModel::now() const
{
    return m_clock ? m_clock() : m_elapsed.elapsed();
}

void UndoViewModel::setClock(std::function<qint64()> clock)
{
    m_clock = std::move(clock);
}
