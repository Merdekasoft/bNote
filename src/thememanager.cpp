#include "thememanager.h"

#include <QApplication>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>
#include <QTimer>

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
{
    loadSettings();

#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged,
            this, &ThemeManager::onSystemColorSchemeChanged);
#endif

    applyMode(m_mode);
}

void ThemeManager::loadSettings()
{
    QSettings s;
    const int stored = s.value("theme/mode", static_cast<int>(Mode::System)).toInt();
    m_mode = (stored >= 0 && stored <= static_cast<int>(Mode::Dark)) ? static_cast<Mode>(stored) : Mode::System;
}

void ThemeManager::setMode(Mode mode)
{
    if (m_mode == mode)
        return;

    m_mode = mode;
    QSettings s;
    s.setValue("theme/mode", static_cast<int>(mode));

    applyMode(mode);
    emit modeChanged(mode);
}

void ThemeManager::onSystemColorSchemeChanged()
{
    // Qt updates the application palette just after the colour-scheme hint changes,
    // so look again on the next event-loop turn instead of reading a stale palette.
    QTimer::singleShot(0, this, [this] {
        if (m_mode == Mode::System)
            applyMode(Mode::System);
    });
}

bool ThemeManager::systemPrefersDark() const
{
    // The palette comes first: it is what the widget style really paints with. The
    // colour-scheme hint can disagree with it (platform theme says "dark" while the
    // style still uses a light palette), and following the hint then gives a window
    // that is half dark and half light.
    const QPalette p = QGuiApplication::palette();
    return p.color(QPalette::Window).lightnessF() < 0.5;
}

void ThemeManager::applyMode(Mode mode)
{
    bool dark = false;
    Theme newTheme;

    switch (mode) {
    case Mode::Light:
        dark = false;
        newTheme = Theme::light();
        break;
    case Mode::Dark:
        dark = true;
        newTheme = Theme::dark();
        break;
    case Mode::System:
    default:
        dark = systemPrefersDark();
        newTheme = dark ? Theme::dark() : Theme::light();
        break;
    }

    m_systemIsDark = dark;
    newTheme.isDark = dark;

    if (m_theme != newTheme) {
        m_theme = newTheme;
        emit themeChanged(m_theme);
    }
}

ThemeManager &ThemeManager::instance()
{
    static ThemeManager inst;
    return inst;
}
