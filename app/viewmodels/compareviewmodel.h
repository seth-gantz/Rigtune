// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_COMPAREVIEWMODEL_H
#define APP_COMPAREVIEWMODEL_H

#include <memory>

#include <QColor>
#include <QObject>
#include <QUuid>
#include <QtQml/qqmlregistration.h>

#include "charttrace.h"

class TracesViewModel;
class Union;

// Compare (DESIGN.md §8), a mode of the workspace: two traces, A (after)
// and B (before), drawn as usual while every other trace is dimmed; a
// Before/After toggle; and the difference A − B as a plot of its own,
// below Magnitude. The difference is the engine's Union, Subtract in the
// dB type, which gives magnitude A (dB) − magnitude B (dB) at every bin,
// and the phase of A relative to B (tst_union; fix 21). The phase
// difference has its own plot below Phase, when one is shown (D76).
class CompareViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    // the pickers' list: every trace with a transfer function, "Main L — live"
    Q_PROPERTY(QStringList candidates READ candidates NOTIFY changed)
    Q_PROPERTY(int a READ a WRITE setA NOTIFY changed)   // an index into candidates, or -1
    Q_PROPERTY(int b READ b WRITE setB NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)       // two different traces chosen
    Q_PROPERTY(QString prompt READ prompt NOTIFY changed)  // what the bar asks for until then
    Q_PROPERTY(int show READ show WRITE setShow NOTIFY changed)
    Q_PROPERTY(QStringList showNames READ showNames CONSTANT)
    Q_PROPERTY(bool showDifference READ showDifference WRITE setShowDifference NOTIFY changed)
    // the difference plot's one trace while it is shown, else none
    Q_PROPERTY(QList<Charts::ChartTrace *> differenceTraces READ differenceTraces NOTIFY changed)
    // textPrimary (§8), set by the interface, which owns the theme
    Q_PROPERTY(QColor differenceColor READ differenceColor WRITE setDifferenceColor NOTIFY differenceColorChanged)
    Q_PROPERTY(QString differenceTitle READ differenceTitle CONSTANT)

public:
    enum Show { Both, Before, After };
    Q_ENUM(Show)

    explicit CompareViewModel(TracesViewModel &traces, QObject *parent = nullptr);
    ~CompareViewModel() override;

    bool active() const;
    QStringList candidates() const;
    int a() const;
    void setA(int index);
    int b() const;
    void setB(int index);
    bool ready() const;
    QString prompt() const;
    int show() const;
    void setShow(int show);
    QStringList showNames() const;
    bool showDifference() const;
    void setShowDifference(bool show);
    QList<Charts::ChartTrace *> differenceTraces() const;
    QColor differenceColor() const;
    void setDifferenceColor(const QColor &color);
    QString differenceTitle() const;

    // C, the action bar, Measure ▸ Compare: the two selected traces, A the
    // live one, or else the newer. With another number selected the bar
    // asks for them.
    Q_INVOKABLE void start();
    Q_INVOKABLE void swap();
    Q_INVOKABLE void cycleShow();   // B: Both, Before, After
    Q_INVOKABLE void done();        // Done, Esc: the traces as they were
    // "Keep difference as a trace": a Difference trace in the Traces panel,
    // an undo step. Returns its row, or -1.
    Q_INVOKABLE int keepDifference();

    QUuid aUuid() const;
    QUuid bUuid() const;
    const Union *difference() const;

signals:
    void activeChanged();
    void changed();
    void differenceColorChanged();

private:
    void refresh();   // the candidates, after the traces changed
    void apply();     // the traces' emphasis and the difference's inputs
    int indexOf(const QUuid &uuid) const;
    QUuid uuidAt(int index) const;

    TracesViewModel &m_traces;
    std::shared_ptr<Union> m_union;
    Charts::ChartTrace *m_chart;
    QList<QUuid> m_candidates;
    QStringList m_names;
    QUuid m_a;
    QUuid m_b;
    QColor m_color = Qt::white;
    int m_show = Both;
    bool m_active = false;
    bool m_showDifference = true;
};

#endif // APP_COMPAREVIEWMODEL_H
