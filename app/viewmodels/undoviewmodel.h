// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_UNDOVIEWMODEL_H
#define APP_UNDOVIEWMODEL_H

#include <functional>

#include <QElapsedTimer>
#include <QObject>
#include <QUndoCommand>
#include <QUndoStack>
#include <QtQml/qqmlregistration.h>

// A step that joins the next step of the same kind (DESIGN.md §14):
// dragging a slider or typing in a field is one step until the focus moves
// (UndoViewModel::endMerge()) or MERGE_MS pass without a change. Steps
// without a key never merge.
class MergingStep : public QUndoCommand
{
public:
    MergingStep(const QString &text, const QString &key, qint64 time);

    int id() const override;
    bool mergeWith(const QUndoCommand *other) override;
    void seal();

    static constexpr qint64 MERGE_MS = 1000;

protected:
    // Takes the other step's result as this one's; false if they cannot
    // join (other traces).
    virtual bool absorb(const MergingStep &other) = 0;
    // True when the joined step changes nothing; the stack then drops it.
    virtual bool empty() const = 0;

private:
    QString m_key;
    qint64 m_time;
    bool m_sealed = false;
};

// The session's undo history (DESIGN.md §14): one QUndoStack for every
// edit the view models make, cleared on New session and Open. The Edit
// menu shows the step's name: "Undo Rename 'Main L'".
class UndoViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(QString undoText READ undoText NOTIFY changed)   // "Undo Rename 'Main L'", or "Undo"
    Q_PROPERTY(QString redoText READ redoText NOTIFY changed)

public:
    explicit UndoViewModel(QObject *parent = nullptr);
    ~UndoViewModel() override;

    bool canUndo() const;
    bool canRedo() const;
    QString undoText() const;
    QString redoText() const;

    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    // The focus moved: the last step takes no more changes (§14).
    Q_INVOKABLE void endMerge();

    // Takes ownership. The stack runs the step's redo() at once.
    void push(QUndoCommand *step);
    // Steps pushed between these become one, named `text`.
    void beginMacro(const QString &text);
    void endMacro();
    void clear();

    // True while a step is undone or redone: the changes it makes are not
    // recorded again.
    bool replaying() const;
    int count() const;
    int index() const;
    QString text(int index) const;
    const QUndoCommand *top() const;   // the step Undo would undo, or nullptr

    // Milliseconds for merging; tests set their own clock.
    qint64 now() const;
    void setClock(std::function<qint64()> clock);

signals:
    void changed();

private:
    QUndoStack m_stack;
    QElapsedTimer m_elapsed;
    std::function<qint64()> m_clock;
    int m_replaying = 0;
};

#endif // APP_UNDOVIEWMODEL_H
