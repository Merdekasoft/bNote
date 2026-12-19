#include "buildbar.h"

#include "translator.h"
#include "thememanager.h"

#include <QHBoxLayout>
#include <QKeySequence>
#include <QToolButton>

namespace {
constexpr int kBarHeight = 28;
constexpr int kButtonHeight = 22;
}

BuildBar::BuildBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("BuildBar"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedHeight(kBarHeight);

    // Bar tipis dan rata seperti status bar Sublime: tombol teks saja, tanpa ikon.
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 0, 6, 0);
    layout->setSpacing(2);

    auto makeButton = [this](const QString &text, const QString &tip) {
        auto *button = new QToolButton(this);
        button->setText(text);
        button->setToolTip(tip);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::NoFocus);
        button->setCursor(Qt::PointingHandCursor);
        button->setFixedHeight(kButtonHeight);
        return button;
    };

    m_buildBtn = makeButton(TR("Build"), TR("Build (Ctrl+B)"));
    m_buildBtn->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
    connect(m_buildBtn, &QToolButton::clicked, this, &BuildBar::buildRequested);
    layout->addWidget(m_buildBtn);

    m_configBtn = makeButton(TR("Config"), TR("Build Configuration"));
    connect(m_configBtn, &QToolButton::clicked, this, &BuildBar::buildConfigRequested);
    layout->addWidget(m_configBtn);

    layout->addStretch();

    auto *btnClose = makeButton(QStringLiteral("\u00D7"), TR("Close Build Bar"));
    btnClose->setObjectName(QStringLiteral("BuildBarClose"));
    connect(btnClose, &QToolButton::clicked, this, &BuildBar::closeRequested);
    layout->addWidget(btnClose);

    applyTheme(themeManager().theme());
}

void BuildBar::applyTheme(const Theme &theme)
{
    auto hex = [](const QColor &c) { return c.name(QColor::HexArgb); };

    // Style sheet bersama dulu, lalu aturan khusus BuildBar yang lebih spesifik
    // menimpa tampilan tombol bawaan (border, radius, padding).
    const QString css = theme.controlStyleSheet() + QStringLiteral(R"CSS(
QWidget#BuildBar { background-color: %1; border-top: 1px solid %2; }
QWidget#BuildBar QToolButton { background-color: transparent; color: %3; border: none; border-radius: 3px; padding: 0px 10px; font-size: 12px; }
QWidget#BuildBar QToolButton:hover { background-color: %4; color: %5; border: none; }
QWidget#BuildBar QToolButton:pressed { background-color: %6; }
QWidget#BuildBar QToolButton:disabled { color: %7; background-color: transparent; }
QWidget#BuildBar QToolButton#BuildBarClose { padding: 0px 8px; font-size: 16px; }
)CSS").arg(hex(theme.statusBackground),
           hex(theme.tabBorder),
           hex(theme.statusForeground),
           hex(theme.statusItemHover),
           hex(theme.onSurface),
           hex(theme.pressed),
           hex(theme.onSurfaceVariant));

    setStyleSheet(css);
}
