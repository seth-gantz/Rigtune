// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewmodels/commandregistry.h"

#include <algorithm>

#include <QFileInfo>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QKeySequence>
#include <QPainter>
#include <QPdfWriter>
#include <QUrl>

#include "persistence/settings.h"

namespace {

constexpr int RECENT = 5;

QStringList words(const QString &text)
{
    QString clean;
    for (const QChar c : text) {
        clean += c.isLetterOrNumber() ? c.toLower() : QChar(' ');
    }
    return clean.split(' ', Qt::SkipEmptyParts);
}

// The sheet's keys (§12): each shortcut in the platform's own wording, with
// the arrow keys as arrows.
QString sheetKey(const QString &portable)
{
    auto text = QKeySequence(portable).toString(QKeySequence::NativeText);
    text.replace(QStringLiteral("Up"), QStringLiteral("\u2191"));
    text.replace(QStringLiteral("Down"), QStringLiteral("\u2193"));
    text.replace(QStringLiteral("Left"), QStringLiteral("\u2190"));
    text.replace(QStringLiteral("Right"), QStringLiteral("\u2192"));
    return text;
}

// sheetKeys {"S", "Shift+S"} reads "S / Shift+S"; {"Ctrl+1", "…", "Ctrl+5"}
// reads "Ctrl+1 … Ctrl+5". Without them, the shortcuts: "Delete, Backspace".
QString sheetKeys(const CommandRegistry::Command &command)
{
    if (command.sheetKeys.isEmpty()) {
        QStringList keys;
        for (const auto &shortcut : command.shortcuts) {
            keys << sheetKey(shortcut);
        }
        return keys.join(QStringLiteral(", "));
    }
    const QString range(QChar(0x2026));
    QString text;
    for (const auto &key : command.sheetKeys) {
        if (key == range) {
            text += QChar(' ') + range + QChar(' ');
            continue;
        }
        if (!text.isEmpty() && !text.endsWith(QChar(' '))) {
            text += QStringLiteral(" / ");
        }
        text += sheetKey(key);
    }
    return text;
}

} // namespace

CommandRegistry::CommandRegistry(Settings &settings, QObject *parent) : QAbstractListModel(parent),
    m_settings(settings), m_recent(settings.recentCommands())
{
}

void CommandRegistry::add(const Command &command)
{
    beginInsertRows({}, static_cast<int>(m_commands.size()), static_cast<int>(m_commands.size()));
    m_commands.push_back(command);
    endInsertRows();
}

void CommandRegistry::setDynamicProvider(std::function<QList<Command>()> provider)
{
    m_dynamic = std::move(provider);
}

int CommandRegistry::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_commands.size());
}

bool CommandRegistry::singleKey(const QString &sequence)
{
    const QKeySequence keys(sequence);
    if (keys.isEmpty()) {
        return false;
    }
    const auto combination = keys[0];
    const auto modifiers = combination.keyboardModifiers() & ~Qt::ShiftModifier & ~Qt::KeypadModifier;
    const auto key = combination.key();
    const bool function = key >= Qt::Key_F1 && key <= Qt::Key_F35;
    return modifiers == Qt::NoModifier && !function && key != Qt::Key_Escape;
}

QVariant CommandRegistry::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_commands.size()) {
        return {};
    }
    const auto &command = m_commands.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case TextRole:
        return textNow(command);
    case IdRole:
        return command.id;
    case MenuRole:
        return command.menu;
    case GroupRole:
        return command.group;
    case ShortcutRole:
        return command.shortcuts.isEmpty() ? QString()
                                           : QKeySequence(command.shortcuts.first()).toString(QKeySequence::NativeText);
    case SequencesRole:
        return command.shortcuts;
    case EnabledRole:
        return !command.enabled || command.enabled();
    case ReasonRole:
        return command.reason ? command.reason() : QString();
    case CheckableRole:
        return static_cast<bool>(command.checked);
    case CheckedRole:
        return command.checked && command.checked();
    case SingleKeyRole:
        return !command.shortcuts.isEmpty() && singleKey(command.shortcuts.first());
    case RunnableRole:
        return static_cast<bool>(command.run);
    }
    return {};
}

QHash<int, QByteArray> CommandRegistry::roleNames() const
{
    return {
        {IdRole, "commandId"},
        {TextRole, "text"},
        {MenuRole, "menu"},
        {GroupRole, "group"},
        {ShortcutRole, "shortcut"},
        {SequencesRole, "sequences"},
        {EnabledRole, "enabled"},
        {ReasonRole, "reason"},
        {CheckableRole, "checkable"},
        {CheckedRole, "checked"},
        {SingleKeyRole, "singleKey"},
        {RunnableRole, "runnable"},
    };
}

QStringList CommandRegistry::menus() const
{
    return {tr("File"), tr("Edit"), tr("Measure"), tr("Signal"), tr("View"), tr("Help")};
}

QStringList CommandRegistry::groups() const
{
    return {tr("Measuring"), tr("Test signal"), tr("Traces"), tr("Plots"), tr("Session"), tr("App")};
}

const CommandRegistry::Command *CommandRegistry::find(const QString &id) const
{
    for (const auto &command : m_commands) {
        if (command.id == id) {
            return &command;
        }
    }
    return nullptr;
}

QList<CommandRegistry::Command> CommandRegistry::dynamicCommands() const
{
    return m_dynamic ? m_dynamic() : QList<Command> {};
}

bool CommandRegistry::trigger(const QString &id)
{
    const Command *command = find(id);
    Command dynamic;
    if (!command) {
        for (const auto &candidate : dynamicCommands()) {
            if (candidate.id == id) {
                dynamic = candidate;
                command = &dynamic;
                break;
            }
        }
    }
    if (!command || !command->run || (command->enabled && !command->enabled())) {
        return false;
    }
    const auto run = command->run;   // the command may change the table
    if (find(id)) {
        m_recent.removeAll(id);
        m_recent.prepend(id);
        while (m_recent.size() > RECENT) {
            m_recent.removeLast();
        }
        m_settings.setRecentCommands(m_recent);
    }
    run();
    refresh();
    return true;
}

bool CommandRegistry::isEnabled(const QString &id) const
{
    const auto *command = find(id);
    return command && (!command->enabled || command->enabled());
}

bool CommandRegistry::isChecked(const QString &id) const
{
    const auto *command = find(id);
    return command && command->checked && command->checked();
}

QString CommandRegistry::reason(const QString &id) const
{
    const auto *command = find(id);
    return command && command->reason && !isEnabled(id) ? command->reason() : QString();
}

QString CommandRegistry::shortcutText(const QString &id) const
{
    const auto *command = find(id);
    return command && !command->shortcuts.isEmpty()
           ? QKeySequence(command->shortcuts.first()).toString(QKeySequence::NativeText) : QString();
}

QString CommandRegistry::text(const QString &id) const
{
    const auto *command = find(id);
    return command ? textNow(*command) : QString();
}

void CommandRegistry::refresh()
{
    if (!m_commands.isEmpty()) {
        emit dataChanged(index(0), index(static_cast<int>(m_commands.size()) - 1),
                         {EnabledRole, ReasonRole, CheckedRole, TextRole});
    }
}

// 3: the query is the initials of the text's words ("ss", Store snapshot);
// 2: every query word starts a word of the text (in any order);
// 1: every query word is somewhere in the text or its keywords;
// 0: no match.
int CommandRegistry::matchScore(const QString &query, const QString &text, const QString &keywords)
{
    const auto queryWords = words(query);
    if (queryWords.isEmpty()) {
        return 1;
    }
    const auto textWords = words(text);
    QString initials;
    for (const auto &word : textWords) {
        initials += word.front();
    }
    if (queryWords.size() == 1 && queryWords.first().size() >= 2 && initials.startsWith(queryWords.first())) {
        return 3;
    }
    const auto all = textWords + words(keywords);
    auto startsAWord = [&all](const QString &q) {
        return std::any_of(all.cbegin(), all.cend(), [&q](const QString &w) { return w.startsWith(q); });
    };
    if (std::all_of(queryWords.cbegin(), queryWords.cend(), startsAWord)) {
        return 2;
    }
    const auto haystack = (text + ' ' + keywords).toLower();
    if (std::all_of(queryWords.cbegin(), queryWords.cend(), [&haystack](const QString &q) {
        return haystack.contains(q);
    })) {
        return 1;
    }
    return 0;
}

QVariantMap CommandRegistry::entry(const Command &command, bool recent) const
{
    const bool enabled = !command.enabled || command.enabled();
    return {
        {"commandId", command.id},
        {"text", textNow(command)},
        {"live", static_cast<bool>(command.liveText)},
        {"shortcut", command.shortcuts.isEmpty()
         ? QString() : QKeySequence(command.shortcuts.first()).toString(QKeySequence::NativeText)},
        {"enabled", enabled},
        {"reason", enabled || !command.reason ? QString() : command.reason()},
        {"menu", command.menu},
        {"recent", recent},
    };
}

QVariantList CommandRegistry::menuEntries(const QString &menu) const
{
    QVariantList list;
    for (const auto &command : m_commands) {
        if (command.menu != menu || !command.run) {
            continue;
        }
        auto map = entry(command, false);
        if (!command.menuText.isEmpty()) {
            map["text"] = command.menuText;
        }
        map["checkable"] = static_cast<bool>(command.checked);
        map["checked"] = command.checked && command.checked();
        map["submenu"] = command.submenu;
        map["separator"] = command.separatorBefore;
        list << map;
    }
    return list;
}

QString CommandRegistry::textNow(const Command &command)
{
    return command.liveText ? command.liveText() : command.text;
}

void CommandRegistry::setSeparatorsBefore(const QStringList &ids)
{
    for (auto &command : m_commands) {
        if (ids.contains(command.id)) {
            command.separatorBefore = true;
        }
    }
}

QVariantList CommandRegistry::search(const QString &query) const
{
    QVariantList list;
    if (words(query).isEmpty()) {
        for (const auto &id : m_recent) {
            if (const auto *command = find(id)) {
                list << entry(*command, true);
            }
        }
        for (const auto &menu : menus() + QStringList {QString()}) {
            for (const auto &command : m_commands) {
                if (command.run && command.menu == menu && !m_recent.contains(command.id)) {
                    list << entry(command, false);
                }
            }
        }
        return list;
    }

    struct Hit {
        int score;
        int order;
        QVariantMap entry;
    };
    std::vector<Hit> hits;
    int order = 0;
    auto consider = [&](const Command &command) {
        if (!command.run) {
            return;
        }
        const int score = matchScore(query, command.text, command.keywords);
        if (score > 0) {
            hits.push_back({score, order, entry(command, m_recent.contains(command.id))});
        }
        ++order;
    };
    for (const auto &command : m_commands) {
        consider(command);
    }
    for (const auto &command : dynamicCommands()) {
        consider(command);
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) {
        return a.score > b.score;
    });
    for (const auto &hit : hits) {
        list << hit.entry;
    }
    return list;
}

QStringList CommandRegistry::recent() const
{
    return m_recent;
}

QVariantList CommandRegistry::sheet(const QString &filter) const
{
    QVariantList list;
    for (const auto &group : groups()) {
        for (const auto &command : m_commands) {
            if (command.group != group || (command.shortcuts.isEmpty() && command.sheetKeys.isEmpty())) {
                continue;
            }
            const auto action = command.sheetText.isEmpty() ? command.text : command.sheetText;
            const auto keyText = sheetKeys(command);
            if (!filter.trimmed().isEmpty() && matchScore(filter, action + ' ' + keyText, command.keywords) == 0) {
                continue;
            }
            list << QVariantMap {{"group", group}, {"keys", keyText}, {"action", action}};
        }
    }
    return list;
}

bool CommandRegistry::exportSheet(const QUrl &file)
{
    const auto path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    const auto rows = sheet();
    bool written = false;
    {
        QPdfWriter writer(path);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setPageMargins(QMarginsF(20, 20, 20, 20), QPageLayout::Millimeter);
        writer.setTitle(tr("Keyboard shortcuts"));
        writer.setCreator(QGuiApplication::applicationDisplayName());
        QPainter painter;
        if (painter.begin(&writer)) {
            // the painter's origin is the margins' corner
            const QRectF page(QPointF(), writer.pageLayout().paintRectPixels(writer.resolution()).size());
            QFont body = QGuiApplication::font();
            body.setPointSizeF(10);
            QFont heading = body;
            heading.setPointSizeF(11);
            heading.setWeight(QFont::DemiBold);
            QFont title = body;
            title.setPointSizeF(16);
            title.setWeight(QFont::DemiBold);
            const qreal line = QFontMetricsF(body, &writer).height() * 1.4;
            const qreal headingLine = QFontMetricsF(heading, &writer).height() * 1.8;
            const qreal keysWidth = page.width() * 0.32;
            painter.setPen(Qt::black);

            qreal y = 0;
            auto text = [&](const QFont &font, qreal x, qreal width, qreal height, const QString &string) {
                painter.setFont(font);
                painter.drawText(QRectF(x, y, width, height), Qt::AlignLeft | Qt::AlignVCenter, string);
            };
            auto room = [&](qreal height) {
                if (y + height > page.height()) {
                    writer.newPage();
                    y = 0;
                }
            };
            const auto name = QGuiApplication::applicationDisplayName();
            const qreal titleLine = QFontMetricsF(title, &writer).height() * 1.6;
            text(title, 0, page.width(), titleLine,
                 name.isEmpty() ? tr("Keyboard shortcuts") : tr("%1 keyboard shortcuts").arg(name));
            y += titleLine;
            QString group;
            for (qsizetype i = 0; i < rows.size(); ++i) {
                const auto row = rows.at(i).toMap();
                if (row.value(QStringLiteral("group")).toString() != group) {
                    group = row.value(QStringLiteral("group")).toString();
                    // a group starts a page if that keeps it on one; a
                    // heading never ends a page
                    qsizetype count = 0;
                    while (i + count < rows.size()
                           && rows.at(i + count).toMap().value(QStringLiteral("group")).toString() == group) {
                        ++count;
                    }
                    const qreal whole = headingLine + line * static_cast<qreal>(count);
                    room(whole <= page.height() ? whole : headingLine + line);
                    text(heading, 0, page.width(), headingLine, group);
                    y += headingLine;
                }
                room(line);
                text(body, 0, keysWidth, line, row.value(QStringLiteral("keys")).toString());
                text(body, keysWidth, page.width() - keysWidth, line, row.value(QStringLiteral("action")).toString());
                y += line;
            }
            written = painter.end();
        }
    }
    if (!written) {
        emit message(tr("Couldn't write %1.").arg(QFileInfo(path).fileName()));
    }
    return written;
}

bool CommandRegistry::isTextInput(QObject *item)
{
    return item && (item->inherits("QQuickTextInput") || item->inherits("QQuickTextEdit"));
}
