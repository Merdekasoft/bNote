#pragma once

#include "theme.h"

#include <QObject>
#include <QSettings>
#include <QStyleHints>

class ThemeManager : public QObject
{
    Q_OBJECT
public:
    enum class Mode { System, Light, Dark };
    Q_ENUM(Mode)

    static ThemeManager &instance();

    Mode mode() const { return m_mode; }
    const Theme &theme() const { return m_theme; }
    bool isDark() const { return m_theme.isDark; }

    void setMode(Mode mode);

signals:
    void themeChanged(const Theme &theme);
    void modeChanged(Mode mode);

private:
    explicit ThemeManager(QObject *parent = nullptr);
    ~ThemeManager() override = default;

    void loadSettings();
    void applyMode(Mode mode);
    void onSystemColorSchemeChanged();
    bool systemPrefersDark() const;

    Theme m_theme;
    Mode m_mode = Mode::System;
    bool m_systemIsDark = false;
};

inline ThemeManager &themeManager() { return ThemeManager::instance(); }