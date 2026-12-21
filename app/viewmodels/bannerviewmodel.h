// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_BANNERVIEWMODEL_H
#define APP_BANNERVIEWMODEL_H

#include <functional>

#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

// The banner area at the top of the plot stack (DESIGN.md §5.9): one
// banner at a time, newest first, each with up to two actions and a close
// button. Closing one shows the one before it. A banner shown again with
// the same id replaces the old one.
class BannerViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(bool visible READ visible NOTIFY changed)
    Q_PROPERTY(QString id READ id NOTIFY changed)
    Q_PROPERTY(QString text READ text NOTIFY changed)
    Q_PROPERTY(int kind READ kind NOTIFY changed)
    Q_PROPERTY(QStringList actions READ actions NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)

public:
    enum Kind { Info, Warning, Error };
    Q_ENUM(Kind)

    using Action = std::function<void(int index)>;

    explicit BannerViewModel(QObject *parent = nullptr);

    bool visible() const;
    QString id() const;
    QString text() const;
    int kind() const;
    QStringList actions() const;
    int count() const;

    void show(const QString &id, const QString &text, int kind = Info, const QStringList &actions = {},
              Action onAction = {});
    void hide(const QString &id);   // wherever it is in the stack
    Q_INVOKABLE bool contains(const QString &id) const;

    Q_INVOKABLE void dismiss();              // the close button
    Q_INVOKABLE void trigger(int action);    // runs it, then dismisses

signals:
    void changed();

private:
    struct Banner {
        QString id;
        QString text;
        int kind = Info;
        QStringList actions;
        Action onAction;
    };
    QList<Banner> m_banners;   // newest first
};

#endif // APP_BANNERVIEWMODEL_H
