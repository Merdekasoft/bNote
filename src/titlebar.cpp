#include "titlebar.h"
#include "icons.h"

#include "bos_window_controls.h"

#include <QAction>
#include <QHBoxLayout>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QWindow>

// ---------------------------------------------------------------------------

constexpr int kTitleMinWidth = 120;

TitleLabel::TitleLabel(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setMinimumWidth(0);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    // Same title text size as BeeShell (12 px).
    QFont f = font();
    f.setPixelSize(12);
    setFont(f);
    setMinimumWidth(kTitleMinWidth);
}

void TitleLabel::setTexts(const QString &main, const QString &sub)
{
    m_main = main;
    m_sub = sub;
    update();
}

void TitleLabel::setColors(const QColor &main, const QColor &sub)
{
    m_mainColor = main;
    m_subColor = sub;
    update();
}

void TitleLabel::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setLayoutDirection(Qt::LeftToRight); // file names and paths must not be reordered in RTL UIs

    QFont mainFont = font();
    mainFont.setWeight(QFont::Medium);
    const QFontMetrics mfm(mainFont);
    const QFontMetrics sfm(font());

    const int gap = 12;
    const int avail = qMax(width(), kTitleMinWidth);
    const QString main = mfm.elidedText(m_main, Qt::ElideMiddle, avail);
    const int mainW = mfm.horizontalAdvance(main);

    QString sub;
    int subW = 0;
    const int room = avail - mainW - gap;
    if (!m_sub.isEmpty() && room > 60) {
        sub = sfm.elidedText(m_sub, Qt::ElideMiddle, room);
        subW = sfm.horizontalAdvance(sub);
    }

    const int total = mainW + (subW ? gap + subW : 0);
    const int x = (avail - total) / 2;

    const QRect mainRect(x, 0, mainW + 2, height());
    p.setFont(mainFont);
    p.setPen(m_mainColor);
    p.drawText(mainRect, Qt::AlignVCenter | Qt::AlignLeft, main);

    if (subW) {
        p.setFont(font());
        p.setPen(m_subColor);
        const QRect subRect(x + mainW + gap, 0, subW + 2, height());
        p.drawText(subRect, Qt::AlignVCenter | Qt::AlignLeft, sub);
    }
}

// ---------------------------------------------------------------------------

TitleBar::TitleBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("TitleBar"));
    // Translucent background agar MainWindow::paintEvent bisa menggambar sudut
    // membulat di area titlebar (seperti hive-qt).
    setAttribute(Qt::WA_TranslucentBackground, true);
    // Geometry rules copied from BeeShell: 34 px bar, 14/12 px side padding, 6 px spacing.
    setFixedHeight(34);

    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(14, 0, 12, 0);
    root->setSpacing(6);

    m_left = new QHBoxLayout;
    m_left->setSpacing(2);
    m_title = new TitleLabel(this);
    m_right = new QHBoxLayout;
    m_right->setSpacing(2);

    root->addLayout(m_left);
    root->addSpacing(8);
    root->addWidget(m_title, 1);
    root->addSpacing(8);
    root->addLayout(m_right);

    // Tombol BOS: digambar dari SVG dekorasi KWin yang sama, ikut berubah saat tema diganti.
    // Ditaruh paling kanan setelah tombol aksi (addRight) agar posisinya sama dengan jendela lain.
    m_controls = new bos::WindowControls(this);
    root->addSpacing(6);
    root->addWidget(m_controls, 0, Qt::AlignVCenter);

    if (QWidget *win = window()) {
        win->installEventFilter(this);
        syncControlsVisibility();
    }
}

void TitleBar::syncControlsVisibility()
{
    if (m_controls && window())
        m_controls->setVisible(!(window()->windowState() & Qt::WindowMaximized));
}

bool TitleBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == window() && event->type() == QEvent::WindowStateChange)
        syncControlsVisibility();
    return QWidget::eventFilter(watched, event);
}

void TitleBar::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    syncControlsVisibility();
}

QToolButton *TitleBar::makeButton(QAction *action, const char *objectName)
{
    auto *b = new QToolButton(this);
    b->setObjectName(QString::fromLatin1(objectName));
    b->setDefaultAction(action);
    b->setAutoRaise(true);  // tombol toolbar Breeze: rata sampai disorot
    b->setFixedSize(30, 30);
    // 22 px adalah ukuran asli tema Breeze; ukuran lain diskalakan dari raster
    // 22 px sehingga ikonnya tampak buram.
    b->setIconSize(QSize(22, 22));
    b->setToolButtonStyle(Qt::ToolButtonIconOnly);
    b->setFocusPolicy(Qt::NoFocus);
    return b;
}

QToolButton *TitleBar::addLeft(QAction *action)
{
    auto *b = makeButton(action);
    m_left->addWidget(b);
    return b;
}

QToolButton *TitleBar::addRight(QAction *action)
{
    auto *b = makeButton(action);
    m_right->insertWidget(m_right->count() - 4, b); // before spacing + window controls
    return b;
}

void TitleBar::addLeftSpacing(int px)
{
    m_left->addSpacing(px);
}

void TitleBar::setMenuButton(QAction *action, QMenu *menu)
{
    m_menu = makeButton(action);
    m_menu->setPopupMode(QToolButton::InstantPopup);
    m_menu->setMenu(menu);
    m_left->insertWidget(0, m_menu);
    m_left->insertSpacing(1, 6);
}

void TitleBar::setTitle(const QString &main, const QString &sub, const QString &tooltip)
{
    m_title->setTexts(main, sub);
    setToolTip(tooltip);
}

void TitleBar::setColors(const QColor &main, const QColor &sub)
{
    m_title->setColors(main, sub);
}

void TitleBar::applyTheme(const Theme &theme)
{
    // Title label colors are set via setColors from MainWindow
    // Update toolbar button icons
    const QColor iconColor = theme.onSurfaceVariant;
    for (QObject *obj : m_left->children()) {
        if (auto *btn = qobject_cast<QToolButton *>(obj)) {
            QAction *act = btn->defaultAction();
            if (act) {
                const QString iconName = act->property("iconName").toString();
                if (!iconName.isEmpty())
                    btn->setIcon(Icons::make(iconName, iconColor));
            }
        }
    }
    for (QObject *obj : m_right->children()) {
        if (auto *btn = qobject_cast<QToolButton *>(obj)) {
            QAction *act = btn->defaultAction();
            if (act) {
                const QString iconName = act->property("iconName").toString();
                if (!iconName.isEmpty())
                    btn->setIcon(Icons::make(iconName, iconColor));
            }
        }
    }
    if (m_menu) {
        QAction *act = m_menu->defaultAction();
        if (act) {
            const QString iconName = act->property("iconName").toString();
            if (!iconName.isEmpty())
                m_menu->setIcon(Icons::make(iconName, iconColor));
        }
    }
}

void TitleBar::updateWindowControls()
{
    // m_controls->updateTheme(); // not available in this bos-window-controls version
}

void TitleBar::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        if (QWindow *w = window()->windowHandle())
            w->startSystemMove();
        e->accept();
        return;
    }
    QWidget::mousePressEvent(e);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        emit maximizeToggleRequested();
        e->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(e);
}
