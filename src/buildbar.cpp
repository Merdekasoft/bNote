#include "buildbar.h"

#include "translator.h"
#include "icons.h"
#include "thememanager.h"

#include <QHBoxLayout>
#include <QToolButton>

BuildBar::BuildBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("BuildBar"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedHeight(36);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 8, 4);
    layout->setSpacing(4);

    m_buildBtn = new QToolButton(this);
    m_buildBtn->setIcon(Icons::make(QStringLiteral("plus"), palette().color(QPalette::Text)));
    m_buildBtn->setText(TR("Build"));
    m_buildBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_buildBtn->setToolTip(TR("Build (Ctrl+B)"));
    m_buildBtn->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
    m_buildBtn->setAutoRaise(true);
    connect(m_buildBtn, &QToolButton::clicked, this, &BuildBar::buildRequested);
    layout->addWidget(m_buildBtn);

    m_configBtn = new QToolButton(this);
    m_configBtn->setIcon(Icons::make(QStringLiteral("configure"), palette().color(QPalette::Text)));
    m_configBtn->setText(TR("Config"));
    m_configBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_configBtn->setToolTip(TR("Build Configuration"));
    m_configBtn->setAutoRaise(true);
    connect(m_configBtn, &QToolButton::clicked, this, &BuildBar::buildConfigRequested);
    layout->addWidget(m_configBtn);

    layout->addStretch();

    auto *btnClose = new QToolButton(this);
    btnClose->setText(QLatin1String("×"));
    btnClose->setToolTip(TR("Close Build Bar"));
    btnClose->setFocusPolicy(Qt::NoFocus);
    btnClose->setAutoRaise(true);
    connect(btnClose, &QToolButton::clicked, this, &BuildBar::closeRequested);
    layout->addWidget(btnClose);

    applyTheme(themeManager().theme());
}

void BuildBar::applyTheme(const Theme &theme)
{
    setStyleSheet(theme.controlStyleSheet());

    const QColor iconColor = theme.onSurfaceVariant;
    m_buildBtn->setIcon(Icons::make("plus", iconColor));
    m_configBtn->setIcon(Icons::make("configure", iconColor));
}
