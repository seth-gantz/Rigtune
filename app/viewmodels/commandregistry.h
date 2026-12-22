// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_COMMANDREGISTRY_H
#define APP_COMMANDREGISTRY_H

#include <functional>

#include <QAbstractListModel>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Settings;

// Every command of the app in one table (DESIGN.md §4, §11, §12): the menu
// bar, the keyboard shortcuts, the command palette and the shortcut sheet
// are all generated from it, so they cannot disagree.
class CommandRegistry : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(int count READ rowCount CONSTANT)
    Q_PROPERTY(QStringList menus READ menus CONSTANT)
    Q_PROPERTY(QStringList groups READ groups CONSTANT)

public:
    struct Command {
        Command(QString id = {}, QString text = {}, QString menu = {}, QString group = {},
                QStringList shortcuts = {}, std::function<void()> run = {})
            : id(std::move(id)), text(std::move(text)), menu(std::move(menu)), group(std::move(group)),
              shortcuts(std::move(shortcuts)), run(std::move(run))
        {
        }

        QString id;
        QString text;                     // sentence case, as in the menu
        QString menu;                     // File, Edit, Measure, Signal, View, Help; empty: palette only
        QString group;                    // shortcut sheet group; empty: not on the sheet
        QStringList shortcuts;            // portable QKeySequence text; the first is shown
        std::function<void()> run;        // empty: a sheet-only row (keys handled where they apply)
        std::function<bool()> enabled;    // empty: always
        std::function<QString()> reason;  // why it is disabled, for the palette
        std::function<bool()> checked;    // non-empty: a checkable item
        QString keywords;                 // more words the palette matches
        QString sheetText;                // the sheet's wording, if not `text`
        QStringList sheetKeys;            // the sheet's keys, if not `shortcuts`: shown "S / Shift+S";
                                          // "…" makes a range ("Ctrl+1 … Ctrl+5")
        QString submenu;                  // "Layouts", "Theme", "Export": a submenu of `menu`
        QString menuText;                 // the menu's wording, if not `text` ("Snapshot…" in Export)
        std::function<QString()> liveText; // the wording now, if it changes ("Undo Rename 'Main L'");
                                           // `text` stays what the palette matches
        bool separatorBefore = false;     // a menu separator above it
    };

    enum Role {
        IdRole = Qt::UserRole + 1,
        TextRole,
        MenuRole,
        GroupRole,
        ShortcutRole,        // native text of the first shortcut
        SequencesRole,       // every shortcut, portable text
        EnabledRole,
        ReasonRole,
        CheckableRole,
        CheckedRole,
        SingleKeyRole,       // no modifier but Shift: only without text focus (§12)
        RunnableRole,
    };

    explicit CommandRegistry(Settings &settings, QObject *parent = nullptr);

    void add(const Command &command);
    // Extra palette entries made on demand ("Go to trace: …").
    void setDynamicProvider(std::function<QList<Command>()> provider);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QStringList menus() const;
    QStringList groups() const;

    Q_INVOKABLE bool trigger(const QString &id);
    Q_INVOKABLE bool isEnabled(const QString &id) const;
    Q_INVOKABLE bool isChecked(const QString &id) const;
    Q_INVOKABLE QString reason(const QString &id) const;   // why it is disabled
    Q_INVOKABLE QString shortcutText(const QString &id) const;
    Q_INVOKABLE QString text(const QString &id) const;
    // Re-reads every command's enabled and checked state.
    Q_INVOKABLE void refresh();

    // The palette's list (§11): words in any order, or initials; an empty
    // query lists the recent commands, then all of them by menu. Each entry:
    // {commandId, text, shortcut, enabled, reason, menu, recent}.
    Q_INVOKABLE QVariantList search(const QString &query) const;
    Q_INVOKABLE QStringList recent() const;

    // The shortcut sheet (§12): [{group, keys, action}], in group order.
    Q_INVOKABLE QVariantList sheet(const QString &filter = {}) const;
    // The whole sheet as a PDF, for printing (§12, D72): A4, black on
    // white, by group. False, with `message`, if it can't be written.
    Q_INVOKABLE bool exportSheet(const QUrl &file);

    // True for a text field or text area: single-key shortcuts stay off
    // while one has focus (§12).
    Q_INVOKABLE static bool isTextInput(QObject *item);

    // One menu of the menu bar (§4), in table order: [{commandId, text,
    // shortcut, enabled, reason, checkable, checked, submenu, separator}].
    Q_INVOKABLE QVariantList menuEntries(const QString &menu) const;
    void setSeparatorsBefore(const QStringList &ids);

    static int matchScore(const QString &query, const QString &text, const QString &keywords = {});


signals:
    void message(const QString &text);   // for a banner

private:
    const Command *find(const QString &id) const;
    QList<Command> dynamicCommands() const;
    static bool singleKey(const QString &sequence);
    static QString textNow(const Command &command);
    QVariantMap entry(const Command &command, bool recent) const;

    Settings &m_settings;
    QList<Command> m_commands;
    std::function<QList<Command>()> m_dynamic;
    QStringList m_recent;
};

#endif // APP_COMMANDREGISTRY_H
