#include "statusbar.h"

#include "translator.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPalette>
#include <QToolButton>

StatusBar::StatusBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("StatusBar"));
    // Sama seperti TitleBar: latar kotak di sini akan menutupi sudut bawah jendela
    // yang membulat, jadi latarnya diserahkan ke MainWindow.
    setFixedHeight(30);
    setAutoFillBackground(true);

    auto *l = new QHBoxLayout(this);
    l->setContentsMargins(14, 0, 8, 0);
    l->setSpacing(2);

    m_pos = new QLabel(this);
    l->addWidget(m_pos);
    l->addStretch(1);

    m_syntaxMenu = new QMenu(this);
    m_tabMenu = new QMenu(this);
    m_eolMenu = new QMenu(this);
    m_encMenu = new QMenu(this);

    m_syntax = makeButton(m_syntaxMenu);
    m_syntax->setText(TR("Text"));
    m_tabs = makeButton(m_tabMenu);
    m_tabs->setText(TR("4"));
    m_eol = makeButton(m_eolMenu);
    m_eol->setText(TR("LF"));
    m_enc = makeButton(m_encMenu);
    m_enc->setText(TR("UTF-8"));
    m_zoom = makeButton(nullptr);
    m_zoom->setText(QStringLiteral("100%"));
    connect(m_zoom, &QToolButton::clicked, this, &StatusBar::zoomResetRequested);

    for (QToolButton *b : {m_syntax, m_tabs, m_eol, m_enc, m_zoom})
        l->addWidget(b);
}

QToolButton *StatusBar::makeButton(QMenu *menu)
{
    auto *b = new QToolButton(this);
    b->setObjectName(QStringLiteral("StatusBtn"));
    b->setFocusPolicy(Qt::NoFocus);
    b->setAutoRaise(true);
    if (menu) {
        b->setMenu(menu);
        b->setPopupMode(QToolButton::InstantPopup);
    }
    return b;
}

void StatusBar::setPosition(int line, int column, int selectedChars)
{
    QString s = TR("Ln %1, Col %2").arg(line).arg(column);
    if (selectedChars > 0)
        s += QStringLiteral("   ") + TR("%1 selected").arg(selectedChars);
    m_pos->setText(s);
}

// Latin technical labels are wrapped in directional isolates so they keep their
// order inside right-to-left (Arabic) layouts.
static QString isolated(const QString &s)
{
    return QChar(0x2066) + s + QChar(0x2069);
}

void StatusBar::setSyntax(const QString &text) { m_syntax->setText(isolated(text)); }
void StatusBar::setTabInfo(const QString &text) { m_tabs->setText(text); }
void StatusBar::setLineEnding(const QString &text) { m_eol->setText(isolated(text)); }
void StatusBar::setEncoding(const QString &text) { m_enc->setText(isolated(text)); }
void StatusBar::setZoom(int percent) { m_zoom->setText(QStringLiteral("%1%").arg(percent)); }

void StatusBar::setTooltips(const QString &syntax, const QString &tabs, const QString &lineEnding,
                            const QString &encoding, const QString &zoom)
{
    m_syntax->setToolTip(syntax);
    m_tabs->setToolTip(tabs);
    m_eol->setToolTip(lineEnding);
    m_enc->setToolTip(encoding);
    m_zoom->setToolTip(zoom);
}

void StatusBar::applyTheme(const Theme &theme)
{
    // Status bar surface and text come from the theme.
    QPalette p = palette();
    p.setColor(QPalette::Window, theme.statusBackground);
    p.setColor(QPalette::WindowText, theme.statusForeground);
    p.setColor(QPalette::Button, theme.statusBackground);
    p.setColor(QPalette::ButtonText, theme.statusForeground);
    p.setColor(QPalette::Text, theme.statusForeground);
    setPalette(p);
    setAutoFillBackground(true);

    m_pos->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
                             .arg(theme.statusForeground.name()));

    // Flat, rounded, borderless buttons. Without these rules the platform
    // style paints its own (white) button background in the dark theme.
    const QString buttonStyle = QStringLiteral(
                                    "QToolButton { background: transparent; color: %1; "
                                    "border: none; border-radius: 6px; padding: 2px 6px; }"
                                    "QToolButton:hover { background-color: %2; }"
                                    "QToolButton:pressed { background-color: %3; }"
                                    "QToolButton:disabled { color: %4; }"
                                    "QToolButton::menu-indicator { image: none; width: 0px; }")
                                    .arg(theme.statusForeground.name(),
                                         theme.statusItemHover.name(),
                                         theme.pressed.name(),
                                         theme.onSurfaceVariant.name());
    for (QToolButton *btn : {m_syntax, m_tabs, m_eol, m_enc, m_zoom})
        btn->setStyleSheet(buttonStyle);

    // Combo popup menus use the menu colours from the theme.
    const QString menuStyle = QStringLiteral(
                                  "QMenu { background-color: %1; color: %2; "
                                  "border: 1px solid %3; border-radius: 6px; padding: 4px; }"
                                  "QMenu::item { padding: 5px 18px 5px 10px; border-radius: 6px; "
                                  "background-color: transparent; }"
                                  "QMenu::item:selected { background-color: %4; color: %2; }"
                                  "QMenu::item:disabled { color: %5; }"
                                  "QMenu::separator { height: 1px; background-color: %3; margin: 4px 8px; }")
                                  .arg(theme.menuBackground.name(),
                                       theme.menuForeground.name(),
                                       theme.menuSeparator.name(),
                                       theme.menuSelected.name(),
                                       theme.onSurfaceVariant.name());

    for (QMenu *menu : {m_syntaxMenu, m_tabMenu, m_eolMenu, m_encMenu}) {
        QPalette mp = menu->palette();
        mp.setColor(QPalette::Window, theme.menuBackground);
        mp.setColor(QPalette::WindowText, theme.menuForeground);
        mp.setColor(QPalette::Base, theme.menuBackground);
        mp.setColor(QPalette::Text, theme.menuForeground);
        mp.setColor(QPalette::Highlight, theme.menuSelected);
        mp.setColor(QPalette::HighlightedText, theme.menuForeground);
        menu->setPalette(mp);
        menu->setStyleSheet(menuStyle);
    }
}
