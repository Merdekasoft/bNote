#include "minimap.h"

#include "editor.h"
#include "thememanager.h"

#include <QAbstractTextDocumentLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocument>
#include <QWheelEvent>

namespace {

constexpr qreal kCharW = 1.4;          // width of one character column
constexpr qreal kLineH = 3.0;          // distance between two lines
constexpr qreal kGlyphH = 2.0;         // height of the bar drawn for a word
constexpr qreal kPadX = 6.0;           // left padding
constexpr qreal kMinIndicatorH = 14.0; // the shaded viewport never gets thinner than this
constexpr int kGlyphAlpha = 170;

struct Geo
{
    int blocks = 1;    // number of text blocks in the document
    qreal vis = 1;     // number of editor lines that fit in the viewport
    int first = 0;     // first visible block
    qreal offset = 0;  // how far the minimap itself is scrolled, in minimap pixels
};

// For long documents the minimap scrolls too, so the shaded viewport always stays inside it.
Geo computeGeo(QPlainTextEdit *e, int height)
{
    Geo g;
    g.blocks = qMax(1, e->document()->blockCount());
    const int lineSpacing = qMax(1, e->fontMetrics().lineSpacing());
    g.vis = qMax<qreal>(1.0, e->viewport()->height() / qreal(lineSpacing));
    g.first = e->cursorForPosition(QPoint(0, 0)).blockNumber();

    const qreal docH = g.blocks * kLineH;
    if (docH > height) {
        const qreal span = g.blocks - g.vis;
        const qreal frac = span > 0 ? qBound<qreal>(0.0, g.first / span, 1.0) : 0.0;
        g.offset = (docH - height) * frac;
    }
    return g;
}

} // namespace

Minimap::Minimap(Editor *editor, QWidget *parent)
    : QWidget(parent)
    , m_theme(themeManager().theme())
{
    setObjectName(QStringLiteral("Minimap"));
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setCursor(Qt::ArrowCursor);

    m_updateTimer.setSingleShot(true);
    m_updateTimer.setInterval(25);
    connect(&m_updateTimer, &QTimer::timeout, this, [this] { update(); });

    setEditor(editor);
}

QSize Minimap::sizeHint() const
{
    return QSize(120, 100);
}

void Minimap::setEditor(Editor *editor)
{
    for (const QMetaObject::Connection &c : std::as_const(m_connections))
        disconnect(c);
    m_connections.clear();

    m_edit = editor;
    if (m_edit) {
        m_connections << connect(m_edit->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] { update(); });
        m_connections << connect(m_edit->document(), &QTextDocument::contentsChanged, this, [this] { scheduleUpdate(); });
        // The syntax highlighter recolours text without changing it; the layout reports that.
        m_connections << connect(m_edit->document()->documentLayout(), &QAbstractTextDocumentLayout::update, this,
                                 [this] { scheduleUpdate(); });
    }
    update();
}

void Minimap::applyTheme(const Theme &theme)
{
    m_theme = theme;
    update();
}

void Minimap::scheduleUpdate()
{
    if (!m_updateTimer.isActive())
        m_updateTimer.start();
}

void Minimap::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), m_theme.minimapBackground);

    if (!m_edit)
        return;

    p.setRenderHint(QPainter::Antialiasing, true);

    QPlainTextEdit *edit = m_edit;
    const QTextDocument *doc = edit->document();
    const Geo g = computeGeo(edit, height());

    // tab width in columns, taken from the editor
    const int spaceW = qMax(1, edit->fontMetrics().horizontalAdvance(QLatin1Char(' ')));
    const int tabCols = qBound(1, qRound(edit->tabStopDistance() / spaceW), 16);

    const int firstLine = qMax(0, int(g.offset / kLineH));
    const int lastLine = qMin(g.blocks - 1, int((g.offset + height()) / kLineH) + 1);
    const qreal maxX = width();

    QColor defaultColor = m_theme.minimapForeground;
    defaultColor.setAlpha(kGlyphAlpha);

    QTextBlock block = doc->findBlockByNumber(firstLine);
    for (int line = firstLine; line <= lastLine && block.isValid(); ++line, block = block.next()) {
        const qreal y = line * kLineH - g.offset + (kLineH - kGlyphH) / 2.0;
        const QString text = block.text();
        if (text.isEmpty())
            continue;
        const QList<QTextLayout::FormatRange> fmts = block.textFormats();

        int fi = 0;
        int col = 0;
        int runStart = 0;
        int runCols = 0;
        QColor runColor;
        auto flush = [&] {
            if (runCols > 0)
                p.fillRect(QRectF(kPadX + runStart * kCharW, y, runCols * kCharW, kGlyphH), runColor);
            runCols = 0;
        };

        for (int i = 0; i < text.size(); ++i) {
            const QChar ch = text.at(i);
            if (ch == QLatin1Char('\t')) {
                flush();
                col += tabCols - (col % tabCols);
                continue;
            }
            if (ch.isSpace()) {
                flush();
                ++col;
                continue;
            }
            if (kPadX + col * kCharW > maxX)
                break;

            while (fi < fmts.size() && fmts.at(fi).start + fmts.at(fi).length <= i)
                ++fi;
            QColor c = defaultColor;
            if (fi < fmts.size() && fmts.at(fi).start <= i) {
                const QBrush brush = fmts.at(fi).format.foreground();
                if (brush.style() != Qt::NoBrush) {
                    c = brush.color();
                    c.setAlpha(kGlyphAlpha);
                }
            }

            if (runCols > 0 && c == runColor && col == runStart + runCols) {
                ++runCols;
            } else {
                flush();
                runStart = col;
                runCols = 1;
                runColor = c;
            }
            ++col;
        }
        flush();
    }

    // Shaded area = what the editor currently shows.
    const qreal top = g.first * kLineH - g.offset;
    const qreal h = qMax(kMinIndicatorH, g.vis * kLineH);
    const QRectF view = QRectF(0, top, width(), h).intersected(QRectF(rect()));
    if (!view.isEmpty()) {
        QColor fill = m_theme.primary;
        fill.setAlpha(m_theme.isDark ? 40 : 34);
        p.fillRect(view, fill);

        QColor edge = m_theme.primary;
        edge.setAlpha(m_theme.isDark ? 120 : 100);
        p.fillRect(QRectF(view.left(), view.top(), view.width(), 1), edge);
        p.fillRect(QRectF(view.left(), view.bottom() - 1, view.width(), 1), edge);
    }
}

void Minimap::scrollToY(qreal y)
{
    if (!m_edit)
        return;
    QPlainTextEdit *edit = m_edit;
    const Geo g = computeGeo(edit, height());
    const int blockNo = qBound(0, int((y + g.offset) / kLineH), g.blocks - 1);
    const QTextBlock block = edit->document()->findBlockByNumber(blockNo);
    // The scroll bar counts visual lines, which differs from block numbers when word wrap is on.
    const int line = block.isValid() ? qMax(0, block.firstLineNumber()) : blockNo;

    QScrollBar *sb = edit->verticalScrollBar();
    sb->setValue(qBound(sb->minimum(), int(line - g.vis / 2.0), sb->maximum()));
}

void Minimap::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        scrollToY(event->position().y());
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void Minimap::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        scrollToY(event->position().y());
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void Minimap::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && m_dragging) {
        m_dragging = false;
        event->accept();
        if (m_edit)
            m_edit->setFocus();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void Minimap::wheelEvent(QWheelEvent *event)
{
    if (!m_edit) {
        QWidget::wheelEvent(event);
        return;
    }
    QScrollBar *sb = m_edit->verticalScrollBar();
    const int steps = event->angleDelta().y() / 120;
    if (steps != 0)
        sb->setValue(sb->value() - steps * sb->singleStep() * 3);
    event->accept();
}
