#include "sublime_tabbar.h"

#include "theme.h"
#include "thememanager.h"

#include <QAction>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QIcon>
#include <QMenu>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QPointF>
#include <QPolygonF>
#include <QSizePolicy>
#include <QSplitter>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
constexpr int kTextPadding = 14;   // jarak teks dari sisi kiri tab
constexpr int kTextGap = 6;        // jarak teks ke tombol close
constexpr int kCloseButton = 14;
constexpr int kCloseMargin = 12;   // jarak tombol close dari sisi kanan tab
constexpr int kTabRadius = 6;
constexpr int kSlant = 8;          // kemiringan sisi tab (dalam px horizontal)
constexpr int kTopInset = 3;       // celah di atas tab
constexpr int kMinTabWidth = 80;
constexpr int kMaxTabWidth = 240;
constexpr int kDotDiameter = 6;
constexpr int kNavButtonWidth = 18;

// Bentuk tab ala Sublime: sudut atas membulat, sisi miring melebar ke bawah.
// Path sengaja dibiarkan terbuka di bagian bawah (untuk fill ditutup otomatis,
// untuk outline tidak ada garis bawah sehingga tab aktif menyatu dengan editor).
QPainterPath tabPath(const QRectF &r)
{
    const qreal h = r.height();
    const qreal s = qMin<qreal>(kSlant, r.width() / 4.0);
    const qreal rad = qMin<qreal>(kTabRadius, h / 2.0);
    const qreal dx = s * rad / h;

    QPainterPath p;
    p.moveTo(r.left(), r.bottom());
    p.lineTo(r.left() + s - dx, r.top() + rad);
    p.quadTo(r.left() + s, r.top(), r.left() + s + rad, r.top());
    p.lineTo(r.right() - s - rad, r.top());
    p.quadTo(r.right() - s, r.top(), r.right() - s + dx, r.top() + rad);
    p.lineTo(r.right(), r.bottom());
    return p;
}

QRectF bodyRect(const QRect &tab)
{
    return QRectF(tab.left() + 0.5,
                  tab.top() + kTopInset + 0.5,
                  tab.width() - 1.0,
                  tab.height() - kTopInset - 0.5);
}

enum class Arrow { Left, Right, Down };

QIcon arrowIcon(Arrow arrow, const QColor &color, int size, qreal dpr)
{
    auto render = [&](const QColor &c) {
        const int px = qRound(size * dpr);
        QPixmap pm(px, px);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);

        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(c);

        const qreal cx = size / 2.0;
        const qreal cy = size / 2.0;
        const qreal a = 2.5;   // setengah panjang segitiga
        const qreal b = 4.0;   // setengah alas segitiga
        QPolygonF poly;
        switch (arrow) {
        case Arrow::Left:
            poly << QPointF(cx - a, cy) << QPointF(cx + a, cy - b) << QPointF(cx + a, cy + b);
            break;
        case Arrow::Right:
            poly << QPointF(cx + a, cy) << QPointF(cx - a, cy - b) << QPointF(cx - a, cy + b);
            break;
        case Arrow::Down:
            poly << QPointF(cx, cy + a) << QPointF(cx - b, cy - a) << QPointF(cx + b, cy - a);
            break;
        }
        p.drawPolygon(poly);
        return pm;
    };

    QColor dim = color;
    dim.setAlphaF(color.alphaF() * 0.3);

    QIcon icon;
    icon.addPixmap(render(color), QIcon::Normal);
    icon.addPixmap(render(dim), QIcon::Disabled);
    return icon;
}
}

SublimeTabWidget::SublimeTabWidget(QWidget *parent, const Theme *theme, QWidget *sidebar, QWidget *minimap)
    : QWidget(parent)
    , m_theme(theme)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_tabBar = new SublimeTabBar(this, theme);
    m_tabBar->setExpanding(false);
    m_tabBar->setDrawBase(false);
    m_tabBar->setElideMode(Qt::ElideRight);
    m_tabBar->setUsesScrollButtons(true);
    m_tabBar->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tabBar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_tabBar->setFixedHeight(SublimeTabBar::kHeight);

    auto makeButton = [this](const QString &tip) {
        auto *button = new QToolButton(this);
        button->setIconSize(QSize(12, 12));
        button->setFixedSize(kNavButtonWidth, SublimeTabBar::kHeight);
        button->setAutoRaise(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::NoFocus);
        button->setToolTip(tip);
        button->setAccessibleName(tip);
        button->setStyleSheet(QStringLiteral(
            "QToolButton { padding: 0px; border: none; background: transparent; }"));
        return button;
    };

    m_prevButton = makeButton(tr("Previous tab"));
    m_nextButton = makeButton(tr("Next tab"));
    m_listButton = makeButton(tr("Show all tabs"));

    connect(m_prevButton, &QToolButton::clicked, this, [this] {
        const int next = m_tabBar->currentIndex() - 1;
        if (next >= 0)
            m_tabBar->setCurrentIndex(next);
    });
    connect(m_nextButton, &QToolButton::clicked, this, [this] {
        const int next = m_tabBar->currentIndex() + 1;
        if (next < m_tabBar->count())
            m_tabBar->setCurrentIndex(next);
    });
    connect(m_listButton, &QToolButton::clicked, this, &SublimeTabWidget::showTabList);

    auto *top = new QHBoxLayout;
    top->setContentsMargins(0, 0, 4, 0);
    top->setSpacing(0);
    top->addWidget(m_prevButton);
    top->addWidget(m_nextButton);
    top->addSpacing(4);
    top->addWidget(m_tabBar, 0);
    top->addStretch(1);
    top->addSpacing(4);
    top->addWidget(m_listButton);
    layout->addLayout(top, 0);
    setStyleSheet(QStringLiteral("QTabBar::tab { margin: 0px; padding: 0px; }"));

    m_splitter = new QSplitter(Qt::Horizontal, this);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setHandleWidth(1);
    m_splitter->addWidget(sidebar);
    m_stack = new QStackedWidget(this);
    m_splitter->addWidget(m_stack);
    m_splitter->addWidget(minimap);
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setStretchFactor(2, 0);
    layout->addWidget(m_splitter, 1);

    connect(m_tabBar, &QTabBar::currentChanged, this, [this](int index) {
        if (index >= 0 && index < m_stack->count())
            m_stack->setCurrentIndex(index);
        emit currentChanged(index);
        updateNavButtons();
    });
    connect(m_tabBar, &SublimeTabBar::tabsChanged, this, &SublimeTabWidget::updateNavButtons);

    // Ikon panah dan warna tab ikut berubah saat tema berganti.
    connect(&themeManager(), &ThemeManager::themeChanged, this, [this](const Theme &t) {
        refreshIcons(&t);
        m_tabBar->update();
        update();
    });

    refreshIcons(theme);
    updateNavButtons();
}

void SublimeTabWidget::paintEvent(QPaintEvent *)
{
    // Baris atas (tombol + tab bar) memakai satu warna latar yang sama.
    QPainter painter(this);
    const QColor bg = m_theme ? m_theme->tabBackground : palette().color(QPalette::Window);
    painter.fillRect(QRect(0, 0, width(), SublimeTabBar::kHeight), bg);
    if (m_theme) {
        painter.setPen(m_theme->tabBorder);
        painter.drawLine(0, SublimeTabBar::kHeight - 1, width(), SublimeTabBar::kHeight - 1);
    }
}

void SublimeTabWidget::refreshIcons(const Theme *theme)
{
    const QColor color = theme ? theme->tabForeground : palette().color(QPalette::WindowText);
    const qreal dpr = devicePixelRatioF();
    m_prevButton->setIcon(arrowIcon(Arrow::Left, color, 12, dpr));
    m_nextButton->setIcon(arrowIcon(Arrow::Right, color, 12, dpr));
    m_listButton->setIcon(arrowIcon(Arrow::Down, color, 12, dpr));
}

void SublimeTabWidget::updateNavButtons()
{
    if (!m_prevButton || !m_nextButton || !m_listButton)
        return;
    const int current = m_tabBar->currentIndex();
    const int total = m_tabBar->count();
    m_prevButton->setEnabled(current > 0);
    m_nextButton->setEnabled(current >= 0 && current < total - 1);
    m_listButton->setEnabled(total > 0);
}

void SublimeTabWidget::showTabList()
{
    if (m_tabBar->count() == 0)
        return;

    QMenu menu(this);
    for (int i = 0; i < m_tabBar->count(); ++i) {
        QString text = m_tabBar->tabText(i);
        text.replace(QLatin1Char('&'), QStringLiteral("&&"));
        if (m_tabBar->isTabModified(i))
            text += QStringLiteral("  \u25CF");
        QAction *action = menu.addAction(text);
        action->setCheckable(true);
        action->setChecked(i == m_tabBar->currentIndex());
        action->setData(i);
    }

    const QPoint pos = m_listButton->mapToGlobal(
        QPoint(m_listButton->width() - menu.sizeHint().width(), m_listButton->height()));
    if (QAction *picked = menu.exec(pos))
        m_tabBar->setCurrentIndex(picked->data().toInt());
}

int SublimeTabWidget::addTab(QWidget *page, const QString &label)
{
    m_stack->addWidget(page);
    return m_tabBar->addTab(label);
}

int SublimeTabWidget::count() const
{
    return m_tabBar->count();
}

QWidget *SublimeTabWidget::widget(int index) const
{
    return m_stack->widget(index);
}

QWidget *SublimeTabWidget::currentWidget() const
{
    return m_stack->currentWidget();
}

int SublimeTabWidget::currentIndex() const
{
    return m_tabBar->currentIndex();
}

void SublimeTabWidget::setCurrentIndex(int index)
{
    m_tabBar->setCurrentIndex(index);
}

int SublimeTabWidget::indexOf(QWidget *page) const
{
    return m_stack->indexOf(page);
}

void SublimeTabWidget::removeTab(int index)
{
    if (index < 0 || index >= m_tabBar->count())
        return;
    if (QWidget *page = m_stack->widget(index))
        m_stack->removeWidget(page);
    m_tabBar->removeTab(index);
}

void SublimeTabWidget::setTabText(int index, const QString &text)
{
    m_tabBar->setTabText(index, text);
}

void SublimeTabWidget::setTabToolTip(int index, const QString &text)
{
    m_tabBar->setTabToolTip(index, text);
}

void SublimeTabWidget::setTabModified(int index, bool modified)
{
    m_tabBar->setTabModified(index, modified);
}

SublimeTabBar::SublimeTabBar(QWidget *parent, const Theme *theme)
    : QTabBar(parent)
    , m_theme(theme)
{
    setMouseTracking(true);
}

void SublimeTabBar::tabInserted(int index)
{
    QTabBar::tabInserted(index);
    if (index >= 0 && index <= m_modified.size())
        m_modified.insert(index, false);
    m_modified.resize(count());
    emit tabsChanged();
}

void SublimeTabBar::tabRemoved(int index)
{
    QTabBar::tabRemoved(index);
    if (index >= 0 && index < m_modified.size())
        m_modified.remove(index);
    m_modified.resize(count());
    m_hoverIndex = -1;
    m_closeHover = -1;
    emit tabsChanged();
}

void SublimeTabBar::setTabModified(int index, bool modified)
{
    if (index < 0 || index >= m_modified.size() || m_modified[index] == modified)
        return;
    m_modified[index] = modified;
    update();
}

bool SublimeTabBar::isTabModified(int index) const
{
    return m_modified.value(index, false);
}

QSize SublimeTabBar::tabSizeHint(int index) const
{
    // Lebar tab mengikuti isi (seperti Sublime), bukan dibagi rata.
    const QFontMetrics fm(font());
    const int textWidth = fm.horizontalAdvance(tabText(index));
    const int width = kTextPadding + textWidth + kTextGap + kCloseButton + kCloseMargin;
    return QSize(qBound(kMinTabWidth, width, kMaxTabWidth), kHeight);
}

QSize SublimeTabBar::minimumTabSizeHint(int) const
{
    return QSize(kMinTabWidth, kHeight);
}

void SublimeTabBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor barColor = m_theme ? m_theme->tabBackground : palette().color(QPalette::Window);
    painter.fillRect(rect(), barColor);
    if (m_theme) {
        painter.setPen(m_theme->tabBorder);
        painter.drawLine(0, height() - 1, width(), height() - 1);
    }

    // Tab tidak aktif dulu, tab aktif terakhir agar menimpa garis bawah.
    const int active = currentIndex();
    for (int i = 0; i < count(); ++i)
        if (i != active)
            drawTab(painter, i);
    if (active >= 0 && active < count())
        drawTab(painter, active);
}

QRect SublimeTabBar::closeRect(int index) const
{
    const QRect tab = tabRect(index);
    if (!tab.isValid())
        return {};
    const int x = tab.left() + tab.width() - kCloseMargin - kCloseButton;
    const int y = tab.top() + kTopInset + (tab.height() - kTopInset - kCloseButton) / 2;
    return QRect(x, y, kCloseButton, kCloseButton);
}

bool SublimeTabBar::isCloseVisible(int index) const
{
    // Tab aktif yang belum berubah selalu menampilkan "x".
    // Tab yang berubah menampilkan titik, dan berganti "x" saat kursor di atasnya.
    if (index == m_hoverIndex)
        return true;
    return index == currentIndex() && !isTabModified(index);
}

void SublimeTabBar::drawTab(QPainter &painter, int index)
{
    if (!m_theme)
        return;
    const QRect tab = tabRect(index);
    if (!tab.isValid())
        return;

    const bool selected = index == currentIndex();
    const bool hovered = index == m_hoverIndex;
    const bool modified = isTabModified(index);
    const bool showClose = isCloseVisible(index);
    const bool showDot = modified && !showClose;

    const QPainterPath path = tabPath(bodyRect(tab));

    if (selected) {
        painter.fillPath(path, m_theme->tabActiveBackground);
        QPen outline(m_theme->tabBorder);
        outline.setWidthF(1.0);
        painter.strokePath(path, outline);
    } else if (hovered) {
        painter.fillPath(path, m_theme->tabHoverBackground);
    } else if (index != count() - 1 && index + 1 != currentIndex()) {
        QColor separator = m_theme->tabBorder;
        separator.setAlpha(140);
        painter.setPen(separator);
        painter.drawLine(QPointF(tab.right() + 0.5, tab.top() + kTopInset + 7),
                         QPointF(tab.right() + 0.5, tab.bottom() - 7));
    }

    // Teks
    const int closeSpace = kCloseMargin + kCloseButton + kTextGap;
    const QRect textRect(tab.left() + kTextPadding,
                         tab.top() + kTopInset,
                         qMax(0, tab.width() - kTextPadding - closeSpace),
                         tab.height() - kTopInset);

    painter.setFont(font());
    painter.setPen(selected ? m_theme->tabActiveForeground
                            : (hovered ? m_theme->onSurface : m_theme->tabForeground));
    const QFontMetrics fm(font());
    const QString shown = fm.elidedText(tabText(index), Qt::ElideRight, textRect.width());
    painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, shown);

    const QRect close = closeRect(index);

    // Titik "belum disimpan" di posisi tombol close
    if (showDot) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_theme->warning);
        painter.drawEllipse(QRectF(close).center(), kDotDiameter / 2.0, kDotDiameter / 2.0);
        painter.setBrush(Qt::NoBrush);
    }

    // Tombol close "x"
    if (showClose) {
        painter.setBrush(Qt::NoBrush);
        if (m_closeHover == index) {
            QColor hoverBackground = m_theme->tabCloseHover;
            hoverBackground.setAlpha(110);
            painter.setPen(Qt::NoPen);
            painter.setBrush(hoverBackground);
            painter.drawRoundedRect(close, 3, 3);
            painter.setBrush(Qt::NoBrush);
        }
        QPen pen(selected || hovered ? m_theme->tabActiveForeground : m_theme->tabForeground);
        pen.setWidthF(1.3);
        pen.setCapStyle(Qt::RoundCap);
        painter.setPen(pen);
        const QPointF c = QRectF(close).center();
        const qreal s = 3.0;
        painter.drawLine(QPointF(c.x() - s, c.y() - s), QPointF(c.x() + s, c.y() + s));
        painter.drawLine(QPointF(c.x() - s, c.y() + s), QPointF(c.x() + s, c.y() - s));
    }
}

void SublimeTabBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        const QPoint pos = event->position().toPoint();
        const int index = tabAt(pos);
        if (index >= 0 && isCloseVisible(index) && closeRect(index).contains(pos)) {
            emit tabCloseRequested(index);
            event->accept();
            return;
        }
    }
    QTabBar::mousePressEvent(event);
}

void SublimeTabBar::mouseReleaseEvent(QMouseEvent *event)
{
    // Klik tengah menutup tab, seperti di Sublime.
    if (event->button() == Qt::MiddleButton) {
        const int index = tabAt(event->position().toPoint());
        if (index >= 0)
            emit tabCloseRequested(index);
        event->accept();
        return;
    }
    QTabBar::mouseReleaseEvent(event);
}

void SublimeTabBar::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint pos = event->position().toPoint();
    const int index = tabAt(pos);
    if (index != m_hoverIndex) {
        m_hoverIndex = index;
        update();
    }
    const int close = (index >= 0 && isCloseVisible(index) && closeRect(index).contains(pos)) ? index : -1;
    if (close != m_closeHover) {
        m_closeHover = close;
        update();
    }
    QTabBar::mouseMoveEvent(event);
}

void SublimeTabBar::leaveEvent(QEvent *event)
{
    m_hoverIndex = -1;
    m_closeHover = -1;
    update();
    QTabBar::leaveEvent(event);
}

void SublimeTabBar::enterEvent(QEnterEvent *event)
{
    m_hoverIndex = tabAt(event->position().toPoint());
    update();
    QTabBar::enterEvent(event);
}
