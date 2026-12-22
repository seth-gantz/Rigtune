// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_APPEARANCEVIEWMODEL_H
#define APP_APPEARANCEVIEWMODEL_H

#include <QColor>
#include <QObject>
#include <QtQml/qqmlregistration.h>

class Settings;

// Theme and interface size (ARCHITECTURE T12, DESIGN.md §9.1, §16.3).
// The colour tokens themselves live in Theme.qml; this decides which set
// is in use. The trace palette is here too, because the view models assign
// trace colours (§9.2) and keep them in step with the theme.
class AppearanceViewModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by AppViewModel")

    Q_PROPERTY(int theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(bool dark READ dark NOTIFY darkChanged)
    Q_PROPERTY(int interfaceScale READ interfaceScale WRITE setInterfaceScale NOTIFY interfaceScaleChanged)
    Q_PROPERTY(bool restartNeeded READ restartNeeded NOTIFY interfaceScaleChanged)
    Q_PROPERTY(bool metricUnits READ metricUnits WRITE setMetricUnits NOTIFY metricUnitsChanged)
    // §17.5: the OS asks for reduced motion (Qt 6.12's motion preference)
    Q_PROPERTY(bool reducedMotion READ reducedMotion NOTIFY reducedMotionChanged)
    // §17.1: the focus ring shows while the keyboard is in use: from a key
    // press until the next mouse, touch or pen press, as a browser's
    // :focus-visible
    Q_PROPERTY(bool keyboardFocusVisible READ keyboardFocusVisible NOTIFY keyboardFocusVisibleChanged)

public:
    enum Theme { Dark, Light, System };
    Q_ENUM(Theme)

    static constexpr int SLOTS = 8;

    explicit AppearanceViewModel(Settings &settings, QObject *parent = nullptr);

    int theme() const;
    void setTheme(int theme);
    bool dark() const;

    int interfaceScale() const;
    void setInterfaceScale(int percent);
    bool restartNeeded() const;

    bool metricUnits() const;
    void setMetricUnits(bool metric);
    bool reducedMotion() const;
    bool keyboardFocusVisible() const
    {
        return m_keyboard;
    }

    // DESIGN.md §9.2, slot 0-7, for the current theme
    QColor slotColor(int slot) const;
    static QColor slotColor(int slot, bool dark);
    // the slot whose colour this is, in either theme; -1 for any other
    static int slotOf(const QColor &color);

    // "12.35 ms (4.24 m)" or "(13.9 ft)", at 343 m/s (D9)
    Q_INVOKABLE QString delayText(double milliseconds) const;
    Q_INVOKABLE QString distanceText(double milliseconds) const;

signals:
    void themeChanged();
    void darkChanged();
    void interfaceScaleChanged();
    void metricUnitsChanged();
    void reducedMotionChanged();
    void keyboardFocusVisibleChanged();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void updateDark();

    Settings &m_settings;
    int m_startScale;
    bool m_dark = true;
    bool m_keyboard = false;
};

#endif // APP_APPEARANCEVIEWMODEL_H
