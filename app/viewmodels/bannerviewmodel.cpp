// SPDX-License-Identifier: GPL-3.0-or-later
#include "bannerviewmodel.h"

#include <algorithm>

BannerViewModel::BannerViewModel(QObject *parent) : QObject(parent) {}

bool BannerViewModel::visible() const
{
    return !m_banners.isEmpty();
}

QString BannerViewModel::id() const
{
    return m_banners.isEmpty() ? QString{} : m_banners.constFirst().id;
}

QString BannerViewModel::text() const
{
    return m_banners.isEmpty() ? QString{} : m_banners.constFirst().text;
}

int BannerViewModel::kind() const
{
    return m_banners.isEmpty() ? Info : m_banners.constFirst().kind;
}

QStringList BannerViewModel::actions() const
{
    return m_banners.isEmpty() ? QStringList{} : m_banners.constFirst().actions;
}

int BannerViewModel::count() const
{
    return static_cast<int>(m_banners.size());
}

void BannerViewModel::show(const QString &id, const QString &text, int kind, const QStringList &actions,
                           Action onAction)
{
    m_banners.removeIf([&id](const Banner &banner) {
        return banner.id == id;
    });
    m_banners.prepend({id, text, kind, actions, std::move(onAction)});
    emit changed();
}

void BannerViewModel::hide(const QString &id)
{
    if (m_banners.removeIf([&id](const Banner &banner) { return banner.id == id; }) > 0) {
        emit changed();
    }
}

bool BannerViewModel::contains(const QString &id) const
{
    return std::any_of(m_banners.cbegin(), m_banners.cend(), [&id](const Banner &banner) {
        return banner.id == id;
    });
}

void BannerViewModel::dismiss()
{
    if (!m_banners.isEmpty()) {
        m_banners.removeFirst();
        emit changed();
    }
}

void BannerViewModel::trigger(int action)
{
    if (m_banners.isEmpty()) {
        return;
    }
    // Taken first: the action may show another banner.
    const Banner banner = m_banners.takeFirst();
    emit changed();
    if (banner.onAction && action >= 0 && action < banner.actions.size()) {
        banner.onAction(action);
    }
}
