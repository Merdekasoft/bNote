#pragma once

#include <QWidget>
#include "theme.h"

class QLabel;
class QMenu;
class QToolButton;

class StatusBar : public QWidget
{
    Q_OBJECT
public:
    explicit StatusBar(QWidget *parent = nullptr);

    void setPosition(int line, int column, int selectedChars);
    void setSyntax(const QString &text);
    void setTabInfo(const QString &text);
    void setLineEnding(const QString &text);
    void setEncoding(const QString &text);
    void setZoom(int percent);
    void setTooltips(const QString &syntax, const QString &tabs, const QString &lineEnding,
                     const QString &encoding, const QString &zoom);
    void applyTheme(const Theme &theme);

    QMenu *syntaxMenu() const { return m_syntaxMenu; }
    QMenu *tabMenu() const { return m_tabMenu; }
    QMenu *lineEndingMenu() const { return m_eolMenu; }
    QMenu *encodingMenu() const { return m_encMenu; }

signals:
    void zoomResetRequested();

private:
    QToolButton *makeButton(QMenu *menu);

    QLabel *m_pos = nullptr;
    QToolButton *m_syntax = nullptr;
    QToolButton *m_tabs = nullptr;
    QToolButton *m_eol = nullptr;
    QToolButton *m_enc = nullptr;
    QToolButton *m_zoom = nullptr;
    QMenu *m_syntaxMenu = nullptr;
    QMenu *m_tabMenu = nullptr;
    QMenu *m_eolMenu = nullptr;
    QMenu *m_encMenu = nullptr;
};
