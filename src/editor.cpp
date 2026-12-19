#include "editor.h"

#include "bracketmatcher.h"
#include "translator.h"

#include <QApplication>
#include <QClipboard>
#include <QCollator>
#include <QContextMenuEvent>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextStream>
#include <QUrl>

namespace {
// Gutter geometry (compact, Sublime-like). Line numbers are right-aligned with 6px padding on both
// sides; bookmarks get their own column and folding has a separate widget.
constexpr int kGutterPadding = 6;
constexpr int kGutterBookmarkWidth = 6;
constexpr int kGutterFoldWidth = 12;
} // namespace

class FoldMarker : public QWidget
{
public:
    explicit FoldMarker(Editor *editor)
        : QWidget(editor), m_editor(editor)
    {
        setMouseTracking(true);
    }

protected:
    void paintEvent(QPaintEvent *e) override
    {
        QPainter p(this);
        // Always paint the whole fold strip, even when folding is off, so no
        // unpainted gap ever shows between the gutter and the editor.
        p.fillRect(e->rect(), m_editor ? m_editor->m_theme.gutterBackground : palette().window());

        if (!m_editor || !m_editor->m_codeFolding)
            return;

        const Theme &theme = m_editor->m_theme;
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setFont(font());

        QTextBlock block = m_editor->firstVisibleBlock();
        int blockNumber = block.blockNumber();
        int top = qRound(m_editor->blockBoundingGeometry(block).translated(m_editor->contentOffset()).top());
        int bottom = top + qRound(m_editor->blockBoundingRect(block).height());

        while (block.isValid() && top <= e->rect().bottom()) {
            if (block.isVisible() && bottom >= e->rect().top()) {
                auto it = m_editor->m_foldMap.constFind(blockNumber);
                if (it != m_editor->m_foldMap.constEnd() && it.value().startLine == blockNumber) {
                    const FoldRegion &region = it.value();
                    const qreal cx = width() / 2.0;
                    const qreal cy = top + (bottom - top) / 2.0;
                    const qreal s = 4.0;

                    p.setPen(QPen(theme.gutterForeground, 1.6, Qt::SolidLine,
                                  Qt::RoundCap, Qt::RoundJoin));
                    p.setBrush(Qt::NoBrush);
                    if (region.folded) {
                        // Collapsed: chevron points right.
                        p.drawLine(QPointF(cx - s / 2, cy - s), QPointF(cx + s / 2, cy));
                        p.drawLine(QPointF(cx + s / 2, cy), QPointF(cx - s / 2, cy + s));
                    } else {
                        // Expanded: chevron points down.
                        p.drawLine(QPointF(cx - s, cy - s / 2), QPointF(cx, cy + s / 2));
                        p.drawLine(QPointF(cx, cy + s / 2), QPointF(cx + s, cy - s / 2));
                    }
                }
            }
            block = block.next();
            top = bottom;
            bottom = top + qRound(m_editor->blockBoundingRect(block).height());
            ++blockNumber;
        }
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton || !m_editor || !m_editor->m_codeFolding)
            return;

        const int clickY = int(e->position().y());
        QTextBlock block = m_editor->firstVisibleBlock();
        int blockNumber = block.blockNumber();
        int top = qRound(m_editor->blockBoundingGeometry(block).translated(m_editor->contentOffset()).top());
        int bottom = top + qRound(m_editor->blockBoundingRect(block).height());

        while (block.isValid() && top <= m_editor->viewport()->height()) {
            if (block.isVisible() && clickY >= top && clickY < bottom) {
                auto it = m_editor->m_foldMap.constFind(blockNumber);
                if (it != m_editor->m_foldMap.constEnd() && it.value().startLine == blockNumber) {
                    m_editor->toggleFoldAtLine(blockNumber);
                }
                break;
            }
            block = block.next();
            top = bottom;
            bottom = top + qRound(m_editor->blockBoundingRect(block).height());
            ++blockNumber;
        }
    }

private:
    Editor *m_editor;
};

// ============================================================================
// SearchOptions
// ============================================================================

QRegularExpression SearchOptions::expression() const
{
    if (text.isEmpty())
        return QRegularExpression();
    QString p = regex ? text : QRegularExpression::escape(text);
    if (wholeWord)
        p = QStringLiteral("\\b(?:") + p + QStringLiteral(")\\b");
    QRegularExpression::PatternOptions po = QRegularExpression::UseUnicodePropertiesOption;
    if (!matchCase)
        po |= QRegularExpression::CaseInsensitiveOption;
    return QRegularExpression(p, po);
}

// ============================================================================
// LineNumberArea
// ============================================================================

class LineNumberArea : public QWidget
{
    Q_OBJECT
public:
    explicit LineNumberArea(Editor *editor);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    Editor *m_editor = nullptr;
};

LineNumberArea::LineNumberArea(Editor *editor)
    : QWidget(editor)
    , m_editor(editor)
{
}

QSize LineNumberArea::sizeHint() const
{
    return QSize(m_editor->lineNumberAreaWidth(), 0);
}

void LineNumberArea::paintEvent(QPaintEvent *event)
{
    m_editor->lineNumberAreaPaintEvent(event);
}

// ============================================================================
// Editor
// ============================================================================

Editor::Editor(QWidget *parent)
    : QPlainTextEdit(parent)
{
    setObjectName(QStringLiteral("Editor"));
    setFrameShape(QFrame::NoFrame);
    setLayoutDirection(Qt::LeftToRight);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    setUndoRedoEnabled(true);
    setCursorWidth(2);
    setMouseTracking(true);
    setAcceptDrops(true);

    m_lineArea = new LineNumberArea(this);
    m_foldMarker = new FoldMarker(this);
    m_highlighter = new SyntaxHighlighter(document());
    m_bracketMatcher = new BracketMatcher(document(), this);

    connect(this, &QPlainTextEdit::blockCountChanged, this, [this] {
        updateLineNumberAreaWidth();
        if (m_codeFolding)
            recalculateFolds();
    });
    connect(this, &QPlainTextEdit::updateRequest, this, &Editor::updateLineNumberArea);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        updateExtraSelections();
        updateBracketHighlight();
        m_lineArea->update();
        m_foldMarker->update();
        emit cursorPositionChangedEx(textCursor());
    });
    connect(this, &QPlainTextEdit::textChanged, this, [this] {
        if (!m_searchRe.pattern().isEmpty())
            updateExtraSelections();
        if (m_codeFolding)
            recalculateFolds();
    });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        if (!m_searchRe.pattern().isEmpty())
            updateExtraSelections();
        m_lineArea->update();
        m_foldMarker->update();
    });
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        m_lineArea->update();
        m_foldMarker->update();
    });

    // Initialize components
    updateLineNumberAreaWidth();
    updateTabStop();
    updateExtraSelections();
    detectIndentation();
}

Editor::~Editor()
{
    delete m_bracketMatcher;
}

QString Editor::documentText() const
{
    QStringList lines;
    lines.reserve(document()->blockCount());
    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next())
        lines << b.text();
    return lines.join(QLatin1Char('\n'));
}

// --- appearance ------------------------------------------------------------

void Editor::applyTheme(const Theme &t)
{
    m_theme = t;
    QPalette p = palette();
    p.setColor(QPalette::Base, t.editorBackground);
    p.setColor(QPalette::Text, t.editorForeground);
    p.setColor(QPalette::Highlight, t.selection);
    p.setColor(QPalette::HighlightedText, t.editorForeground);
    p.setColor(QPalette::Button, t.gutterBackground);
    p.setColor(QPalette::ButtonText, t.gutterForeground);
    p.setColor(QPalette::Mid, t.gutterBorder);
    setPalette(p);
    m_highlighter->setTheme(t);
    updateExtraSelections();
    m_lineArea->update();
    m_foldMarker->update();
    updateLineNumberAreaWidth();
}

void Editor::setShowLineNumbers(bool on)
{
    m_showLineNumbers = on;
    updateLineNumberAreaWidth();
    m_lineArea->setVisible(on);
}

void Editor::setHighlightCurrentLine(bool on)
{
    m_highlightLine = on;
    updateExtraSelections();
}

void Editor::setWrap(bool on)
{
    setLineWrapMode(on ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
}

void Editor::setTabWidth(int width)
{
    m_tabWidth = qBound(1, width, 16);
    updateTabStop();
    updateIndentationFromText();
}

void Editor::setInsertSpaces(bool on)
{
    m_insertSpaces = on;
    updateIndentationFromText();
}

void Editor::setAutoIndent(bool on)
{
    m_autoIndent = on;
}

void Editor::setAutoCloseBrackets(bool on)
{
    m_autoCloseBrackets = on;
}

void Editor::setBracketMatching(bool on)
{
    m_bracketMatching = on;
    updateBracketHighlight();
}

void Editor::setVisibleWhitespace(bool on)
{
    m_visibleWhitespace = on;
    updateVisibleWhitespace();
}

void Editor::setCodeFolding(bool on)
{
    m_codeFolding = on;
    if (on) {
        recalculateFolds();
    } else {
        m_foldRegions.clear();
        m_foldMap.clear();
    }
    updateLineNumberAreaWidth();
    m_foldMarker->update();
}

void Editor::setRulersEnabled(bool on)
{
    m_rulersEnabled = on;
    updateRulers();
}

void Editor::setRulerColumns(const QList<int> &columns)
{
    m_rulerColumns = columns;
    updateRulers();
}

void Editor::setMinimapEnabled(bool on)
{
    // Minimap is handled by MainWindow
}

Syntax Editor::syntax() const
{
    return m_highlighter->syntax();
}

void Editor::setSyntax(Syntax s)
{
    m_highlighter->setSyntax(s);
    if (m_codeFolding)
        recalculateFolds();
}

// --- indentation detection -------------------------------------------------

QString Editor::detectIndentStyle(const QString &text)
{
    int spaces = 0, tabs = 0;
    for (const QChar &ch : text) {
        if (ch == QLatin1Char(' '))
            ++spaces;
        else if (ch == QLatin1Char('\t'))
            ++tabs;
        else if (!ch.isSpace())
            break;
    }
    return spaces > tabs ? QStringLiteral("spaces") : QStringLiteral("tabs");
}

bool Editor::detectUsesSpaces(const QString &text)
{
    return detectIndentStyle(text) == QStringLiteral("spaces");
}

int Editor::detectTabWidth(const QString &text)
{
    QStringList lines = text.split(QChar::ParagraphSeparator);
    QMap<int, int> widths;
    for (const QString &line : lines) {
        int leading = 0;
        for (const QChar &ch : line) {
            if (ch == QLatin1Char(' '))
                ++leading;
            else if (ch == QLatin1Char('\t'))
                leading += 4; // assume tab = 4 for detection
            else
                break;
        }
        if (leading > 0)
            widths[leading]++;
    }
    if (widths.isEmpty())
        return 4;
    // Find most common non-zero width
    int maxCount = 0, bestWidth = 4;
    for (auto it = widths.constBegin(); it != widths.constEnd(); ++it) {
        if (it.value() > maxCount) {
            maxCount = it.value();
            bestWidth = it.key();
        }
    }
    return qBound(1, bestWidth, 16);
}

void Editor::detectIndentation()
{
    QString text = documentText();
    if (text.isEmpty())
        return;

    bool spaces = detectUsesSpaces(text);
    int width = detectTabWidth(text);

    m_insertSpaces = spaces;
    m_tabWidth = qBound(1, width, 16);
    updateTabStop();
    emit indentationChanged(spaces, m_tabWidth);
}

void Editor::convertIndentation(bool toSpaces)
{
    if (m_insertSpaces == toSpaces)
        return;

    QTextCursor cursor(document());
    cursor.beginEditBlock();

    for (QTextBlock block = document()->begin(); block.isValid(); block = block.next()) {
        QString text = block.text();
        QString leading;
        for (const QChar &ch : text) {
            if (ch == QLatin1Char(' ') || ch == QLatin1Char('\t'))
                leading += ch;
            else
                break;
        }
        if (leading.isEmpty())
            continue;

        QString newLeading;
        if (toSpaces) {
            int spaces = 0;
            for (const QChar &ch : leading) {
                if (ch == QLatin1Char('\t'))
                    spaces += m_tabWidth - (spaces % m_tabWidth);
                else
                    ++spaces;
            }
            newLeading = QString(spaces, QLatin1Char(' '));
        } else {
            int spaces = leading.count(QLatin1Char(' '));
            int tabs = spaces / m_tabWidth;
            int rem = spaces % m_tabWidth;
            newLeading = QString(tabs, QLatin1Char('\t')) + QString(rem, QLatin1Char(' '));
        }

        QTextCursor c(block);
        c.setPosition(block.position());
        c.setPosition(block.position() + leading.length(), QTextCursor::KeepAnchor);
        c.insertText(newLeading);
    }

    cursor.endEditBlock();
    m_insertSpaces = toSpaces;
    emit indentationChanged(toSpaces, m_tabWidth);
}

void Editor::reindentDocument()
{
    QTextCursor cursor(document());
    cursor.beginEditBlock();

    for (QTextBlock block = document()->begin(); block.isValid(); block = block.next()) {
        if (block.text().trimmed().isEmpty())
            continue;

        QString leading;
        for (const QChar &ch : block.text()) {
            if (ch == QLatin1Char(' ') || ch == QLatin1Char('\t'))
                leading += ch;
            else
                break;
        }

        // Calculate expected indent based on previous lines
        int expectedIndent = 0;
        QTextBlock prev = block.previous();
        while (prev.isValid() && prev.text().trimmed().isEmpty())
            prev = prev.previous();

        if (prev.isValid()) {
            QString prevText = prev.text().trimmed();
            if (prevText.endsWith(QLatin1Char('{')) || prevText.endsWith(QLatin1Char('[')) ||
                prevText.endsWith(QLatin1Char('(')) ||
                (syntax() == Syntax::Python && prevText.endsWith(QLatin1Char(':')))) {
                expectedIndent = m_tabWidth;
            }
        }

        QString newLeading = m_insertSpaces
            ? QString(expectedIndent, QLatin1Char(' '))
            : QString(expectedIndent / m_tabWidth, QLatin1Char('\t'));

        if (leading != newLeading) {
            QTextCursor c(block);
            c.setPosition(block.position());
            c.setPosition(block.position() + leading.length(), QTextCursor::KeepAnchor);
            c.insertText(newLeading);
        }
    }

    cursor.endEditBlock();
}

QString Editor::indentationInfo() const
{
    return QString(TR("%1: %2"))
        .arg(m_insertSpaces ? TR("Spaces") : TR("Tabs"))
        .arg(m_tabWidth);
}

// --- line operations -------------------------------------------------------

void Editor::insertLineAbove()
{
    if (isReadOnly())
        return;
    QTextCursor c = textCursor();
    c.movePosition(QTextCursor::StartOfBlock);
    c.insertBlock();
    c.movePosition(QTextCursor::PreviousBlock);
    if (m_autoIndent) {
        QString prevText = c.block().text();
        QString indent;
        for (const QChar &ch : prevText) {
            if (ch == QLatin1Char(' ') || ch == QLatin1Char('\t'))
                indent += ch;
            else
                break;
        }
        c.insertText(indent);
    }
    setTextCursor(c);
}

void Editor::insertLineBelow()
{
    if (isReadOnly())
        return;
    QTextCursor c = textCursor();
    c.movePosition(QTextCursor::EndOfBlock);
    c.insertBlock();
    if (m_autoIndent) {
        QString lineText = c.block().previous().text();
        QString indent;
        for (const QChar &ch : lineText) {
            if (ch == QLatin1Char(' ') || ch == QLatin1Char('\t'))
                indent += ch;
            else
                break;
        }
        c.insertText(indent);
    }
    setTextCursor(c);
}

void Editor::joinLines()
{
    if (isReadOnly())
        return;
    QTextCursor c = textCursor();
    c.beginEditBlock();
    if (c.hasSelection()) {
        QTextCursor lc = linesCursor();
        QString text = lc.selectedText();
        text.replace(QChar::ParagraphSeparator, QLatin1Char(' '));
        // Normalize spaces
        text.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
        lc.insertText(text);
    } else {
        // Join with next line
        c.movePosition(QTextCursor::EndOfBlock);
        c.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
        QString text = c.selectedText();
        text.replace(QChar::ParagraphSeparator, QLatin1Char(' '));
        text.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
        c.insertText(text.trimmed());
    }
    c.endEditBlock();
    setTextCursor(c);
}

void Editor::toggleComment()
{
    if (isReadOnly())
        return;
    QTextCursor c = textCursor();
    if (!c.hasSelection()) {
        c.select(QTextCursor::LineUnderCursor);
    }

    QStringList lines = c.selectedText().split(QChar::ParagraphSeparator);
    Syntax syn = syntax();
    QString lineComment;

    switch (syn) {
    case Syntax::Cpp: case Syntax::Java: case Syntax::JavaScript:
    case Syntax::Css: case Syntax::Sql:
        lineComment = QStringLiteral("//");
        break;
    case Syntax::Python: case Syntax::Shell: case Syntax::Config:
        lineComment = QStringLiteral("#");
        break;
    case Syntax::Html:
        // HTML comments are block style
        lineComment.clear();
        break;
    default:
        lineComment = QStringLiteral("#");
    }

    if (lineComment.isEmpty())
        return;

    bool allCommented = true;
    for (const QString &line : lines) {
        QString trimmed = line.trimmed();
        if (!trimmed.isEmpty() && !trimmed.startsWith(lineComment)) {
            allCommented = false;
            break;
        }
    }

    c.beginEditBlock();
    QTextCursor lc = c;
    for (int i = 0; i < lines.size(); ++i) {
        lc.movePosition(QTextCursor::StartOfBlock);
        if (allCommented) {
            // Uncomment
            QString line = lines[i];
            int pos = line.indexOf(lineComment);
            if (pos >= 0) {
                lc.setPosition(lc.position() + pos);
                lc.setPosition(lc.position() + lineComment.length(), QTextCursor::KeepAnchor);
                lc.removeSelectedText();
            }
        } else {
            // Comment
            lc.insertText(lineComment + QLatin1Char(' '));
        }
        if (i < lines.size() - 1)
            lc.movePosition(QTextCursor::NextBlock);
    }
    c.endEditBlock();
}

void Editor::toggleBlockComment()
{
    if (isReadOnly())
        return;
    QTextCursor c = textCursor();
    if (!c.hasSelection())
        return;

    QString startComment, endComment;
    Syntax syn = syntax();
    switch (syn) {
    case Syntax::Cpp: case Syntax::Java: case Syntax::JavaScript:
    case Syntax::Css: case Syntax::Sql:
        startComment = QStringLiteral("/*");
        endComment = QStringLiteral("*/");
        break;
    case Syntax::Python:
        startComment = endComment = QStringLiteral("\"\"\"");
        break;
    case Syntax::Html:
        startComment = QStringLiteral("<!--");
        endComment = QStringLiteral("-->");
        break;
    default:
        return;
    }

    int selStart = c.selectionStart();
    int selEnd = c.selectionEnd();

    c.beginEditBlock();
    c.setPosition(selEnd);
    c.insertText(endComment);
    c.setPosition(selStart);
    c.insertText(startComment);
    c.endEditBlock();
}

// --- search ----------------------------------------------------------------

bool Editor::find(const SearchOptions &opts, bool backward, bool wrap)
{
    const QRegularExpression re = opts.expression();
    if (re.pattern().isEmpty() || !re.isValid())
        return false;

    QTextDocument::FindFlags flags;
    if (backward)
        flags |= QTextDocument::FindBackward;

    QTextCursor c = document()->find(re, textCursor(), flags);
    if (c.isNull() && wrap) {
        QTextCursor from(document());
        from.movePosition(backward ? QTextCursor::End : QTextCursor::Start);
        c = document()->find(re, from, flags);
    }
    if (c.isNull())
        return false;
    setTextCursor(c);
    return true;
}

bool Editor::replaceCurrent(const SearchOptions &opts)
{
    const QRegularExpression re = opts.expression();
    if (re.pattern().isEmpty() || !re.isValid())
        return false;

    QTextCursor c = textCursor();
    if (c.hasSelection()) {
        QString sel = c.selectedText();
        const auto m = re.match(sel);
        if (m.hasMatch() && m.capturedStart() == 0 && m.capturedLength() == sel.length()) {
            c.insertText(opts.regex ? sel.replace(re, opts.replacement) : opts.replacement);
            setTextCursor(c);
        }
    }
    return find(opts, false, true);
}

int Editor::replaceAll(const SearchOptions &opts)
{
    const QRegularExpression re = opts.expression();
    if (re.pattern().isEmpty() || !re.isValid() || isReadOnly())
        return 0;

    int count = 0;
    QTextCursor edit(document());
    edit.beginEditBlock();
    QTextCursor pos(document());
    while (true) {
        QTextCursor f = document()->find(re, pos);
        if (f.isNull())
            break;
        if (f.selectionStart() == f.selectionEnd()) {
            pos = f;
            if (!pos.movePosition(QTextCursor::NextCharacter))
                break;
            continue;
        }
        QString sel = f.selectedText();
        f.insertText(opts.regex ? sel.replace(re, opts.replacement) : opts.replacement);
        pos = f;
        ++count;
    }
    edit.endEditBlock();
    return count;
}

void Editor::searchStats(const SearchOptions &opts, int &index, int &total) const
{
    index = 0;
    total = 0;
    const QRegularExpression re = opts.expression();
    if (re.pattern().isEmpty() || !re.isValid())
        return;

    const QTextCursor cur = textCursor();
    const int selStart = cur.selectionStart();
    const int selEnd = cur.selectionEnd();
    const int cap = 10000;

    for (QTextBlock b = document()->begin(); b.isValid() && total < cap; b = b.next()) {
        for (auto it = re.globalMatch(b.text()); it.hasNext() && total < cap;) {
            const auto m = it.next();
            if (m.capturedLength() == 0)
                continue;
            ++total;
            if (b.position() + m.capturedStart() == selStart && b.position() + m.capturedEnd() == selEnd)
                index = total;
        }
    }
}

void Editor::setSearchHighlight(const SearchOptions &opts)
{
    const QRegularExpression re = opts.expression();
    m_searchRe = re.isValid() ? re : QRegularExpression();
    updateExtraSelections();
}

void Editor::goToLine(int line)
{
    const QTextBlock b = document()->findBlockByNumber(qBound(1, line, blockCount()) - 1);
    QTextCursor c(b);
    setTextCursor(c);
    centerCursor();
}

// --- multi-cursor ----------------------------------------------------------

void Editor::addCursor(const QTextCursor &cursor)
{
    QTextCursor c = cursor;
    if (c.isNull())
        return;
    m_cursors.append(c);
    m_multiCursorMode = true;
    updateExtraSelections();
    emit multiCursorChanged();
}

void Editor::removeCursor(int index)
{
    if (index >= 0 && index < m_cursors.size()) {
        m_cursors.removeAt(index);
        if (m_cursors.size() <= 1) {
            m_multiCursorMode = false;
            m_cursors.clear();
        }
        updateExtraSelections();
        emit multiCursorChanged();
    }
}

void Editor::mergeCursors()
{
    // Merge overlapping cursors
    std::sort(m_cursors.begin(), m_cursors.end(), [](const QTextCursor &a, const QTextCursor &b) {
        return a.position() < b.position();
    });

    QList<QTextCursor> merged;
    for (const QTextCursor &c : m_cursors) {
        if (merged.isEmpty() || c.position() > merged.last().position() + 1) {
            merged.append(c);
        } else {
            // Extend last cursor
            QTextCursor &last = merged.last();
            last.setPosition(qMax(last.position(), c.position()), QTextCursor::KeepAnchor);
        }
    }
    m_cursors = merged;
    updateExtraSelections();
}

void Editor::normalizeCursors()
{
    for (QTextCursor &c : m_cursors) {
        if (c.anchor() > c.position())
            c.setPosition(c.anchor(), QTextCursor::KeepAnchor);
    }
}

QList<QTextCursor> Editor::getAllCursors() const
{
    if (m_multiCursorMode && !m_cursors.isEmpty())
        return m_cursors;
    return {textCursor()};
}

void Editor::applyToAllCursors(std::function<void(QTextCursor &)> fn)
{
    if (!m_multiCursorMode || m_cursors.isEmpty()) {
        QTextCursor c = textCursor();
        fn(c);
        setTextCursor(c);
        return;
    }

    // Sort cursors by position (reverse for insertions to not invalidate positions)
    QList<QTextCursor> cursors = m_cursors;
    std::sort(cursors.begin(), cursors.end(), [](const QTextCursor &a, const QTextCursor &b) {
        return a.position() > b.position();
    });

    for (QTextCursor &c : cursors) {
        fn(c);
    }

    // Update cursor list with new positions
    m_cursors = cursors;
    std::sort(m_cursors.begin(), m_cursors.end(), [](const QTextCursor &a, const QTextCursor &b) {
        return a.position() < b.position();
    });

    setTextCursor(m_cursors.first());
    updateExtraSelections();
}

void Editor::ensureSingleCursor()
{
    if (m_multiCursorMode) {
        m_cursors.clear();
        m_multiCursorMode = false;
        updateExtraSelections();
        emit multiCursorChanged();
    }
}

void Editor::addCursorAbove()
{
    ensureSingleCursor();
    QTextCursor c = textCursor();
    int line = c.blockNumber();
    if (line > 0) {
        QTextBlock block = document()->findBlockByNumber(line - 1);
        QTextCursor nc(block);
        nc.movePosition(QTextCursor::StartOfBlock, QTextCursor::MoveAnchor);
        nc.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        addCursor(nc);
    }
}

void Editor::addCursorBelow()
{
    ensureSingleCursor();
    QTextCursor c = textCursor();
    int line = c.blockNumber();
    if (line < blockCount() - 1) {
        QTextBlock block = document()->findBlockByNumber(line + 1);
        QTextCursor nc(block);
        nc.movePosition(QTextCursor::StartOfBlock, QTextCursor::MoveAnchor);
        nc.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        addCursor(nc);
    }
}

void Editor::addCursorAt(const QPoint &pos)
{
    QTextCursor c = cursorForPosition(pos);
    if (!m_multiCursorMode) {
        m_cursors.append(textCursor());
    }
    addCursor(c);
}

void Editor::selectNextOccurrence()
{
    if (isReadOnly())
        return;
    QTextCursor c = textCursor();
    if (!c.hasSelection()) {
        c.select(QTextCursor::WordUnderCursor);
        if (c.selectedText().isEmpty())
            return;
    }

    QString word = c.selectedText();
    QRegularExpression re(QRegularExpression::escape(word), QRegularExpression::UseUnicodePropertiesOption);
    QTextCursor found = document()->find(re, c, QTextDocument::FindCaseSensitively);
    if (!found.isNull()) {
        if (!m_multiCursorMode) {
            m_cursors.append(c);
            m_multiCursorMode = true;
        }
        addCursor(found);
    }
}

void Editor::skipNextOccurrence()
{
    if (!m_multiCursorMode || m_cursors.isEmpty())
        return;

    QTextCursor last = m_cursors.last();
    QString word = last.selectedText();
    if (word.isEmpty())
        return;

    QRegularExpression re(QRegularExpression::escape(word), QRegularExpression::UseUnicodePropertiesOption);
    QTextCursor found = document()->find(re, last, QTextDocument::FindCaseSensitively);
    if (!found.isNull()) {
        m_cursors.last() = found;
        updateExtraSelections();
        emit multiCursorChanged();
    }
}

void Editor::selectAllOccurrences()
{
    if (isReadOnly())
        return;
    QTextCursor c = textCursor();
    if (!c.hasSelection()) {
        c.select(QTextCursor::WordUnderCursor);
        if (c.selectedText().isEmpty())
            return;
    }

    QString word = c.selectedText();
    QRegularExpression re(QRegularExpression::escape(word), QRegularExpression::UseUnicodePropertiesOption);

    m_cursors.clear();
    m_cursors.append(c);

    QTextCursor pos(document());
    pos.movePosition(QTextCursor::Start);
    while (true) {
        QTextCursor f = document()->find(re, pos, QTextDocument::FindCaseSensitively);
        if (f.isNull())
            break;
        if (f.selectionStart() != f.selectionEnd()) {
            m_cursors.append(f);
        }
        pos = f;
        if (!pos.movePosition(QTextCursor::NextCharacter))
            break;
    }

    m_multiCursorMode = true;
    updateExtraSelections();
    emit multiCursorChanged();
}

void Editor::splitSelectionIntoLines()
{
    if (!m_multiCursorMode || m_cursors.isEmpty())
        return;

    QList<QTextCursor> newCursors;
    for (const QTextCursor &c : m_cursors) {
        if (!c.hasSelection())
            continue;
        QTextCursor lc = c;
        int startBlock = lc.selectionStart() / (lc.block().length() + 1);
        int endBlock = lc.selectionEnd() / (lc.block().length() + 1);
        // Simplified: split by lines
        QTextCursor lineCursor(document()->findBlockByNumber(lc.blockNumber()));
        lineCursor.movePosition(QTextCursor::StartOfBlock);
        lineCursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        newCursors.append(lineCursor);
    }

    m_cursors = newCursors;
    updateExtraSelections();
    emit multiCursorChanged();
}

void Editor::clearMultiCursor()
{
    ensureSingleCursor();
}

// --- bookmarks -------------------------------------------------------------

void Editor::toggleBookmark()
{
    int line = textCursor().blockNumber();
    if (m_bookmarks.contains(line)) {
        m_bookmarks.remove(line);
    } else {
        m_bookmarks.insert(line);
    }
    updateBookmarkMarkers();
    emit bookmarkToggled(line);
    m_lineArea->update();
}

void Editor::nextBookmark()
{
    int current = textCursor().blockNumber();
    for (int i = current + 1; i < blockCount(); ++i) {
        if (m_bookmarks.contains(i)) {
            goToLine(i + 1);
            return;
        }
    }
    // Wrap
    for (int i = 0; i <= current; ++i) {
        if (m_bookmarks.contains(i)) {
            goToLine(i + 1);
            return;
        }
    }
}

void Editor::prevBookmark()
{
    int current = textCursor().blockNumber();
    for (int i = current - 1; i >= 0; --i) {
        if (m_bookmarks.contains(i)) {
            goToLine(i + 1);
            return;
        }
    }
    // Wrap
    for (int i = blockCount() - 1; i > current; --i) {
        if (m_bookmarks.contains(i)) {
            goToLine(i + 1);
            return;
        }
    }
}

void Editor::clearBookmarks()
{
    m_bookmarks.clear();
    updateBookmarkMarkers();
    m_lineArea->update();
}

QList<int> Editor::bookmarkedLines() const
{
    QList<int> lines = m_bookmarks.values();
    std::sort(lines.begin(), lines.end());
    return lines;
}

// --- snippets --------------------------------------------------------------

void Editor::expandSnippet(const QString &trigger)
{
    // Would integrate with SnippetManager
    // For now, just a placeholder
}

bool Editor::hasActiveSnippet() const
{
    return m_snippetMode;
}

void Editor::cancelSnippet()
{
    m_snippetMode = false;
    m_snippetPlaceholders.clear();
    m_snippetPlaceholder = 0;
}

void Editor::enterSnippetMode(const QString &content)
{
    m_snippetMode = true;
    m_snippetPlaceholder = 0;
    m_snippetPlaceholders.clear();

    QTextCursor c = textCursor();
    c.beginEditBlock();
    c.insertText(content);
    c.endEditBlock();
    setTextCursor(c);
}

void Editor::nextSnippetPlaceholder()
{
    if (!m_snippetMode || m_snippetPlaceholders.isEmpty())
        return;

    if (m_snippetPlaceholder < m_snippetPlaceholders.size()) {
        setTextCursor(m_snippetPlaceholders[m_snippetPlaceholder]);
        ++m_snippetPlaceholder;
    } else {
        cancelSnippet();
    }
}

// --- macros ----------------------------------------------------------------

void Editor::startMacroRecording(const QString &name)
{
    if (!m_macroRecorder) {
        // Would create MacroRecorder instance
    }
    m_recordingMacro = true;
    m_macroActions.clear();
}

void Editor::stopMacroRecording()
{
    m_recordingMacro = false;
    // Would stop MacroRecorder and save macro
}

void Editor::playMacro(const QString &name)
{
    // Would play macro via MacroPlayer
}

// --- indentation detection from text ---------------------------------------

void Editor::updateIndentationFromText()
{
    QString text = documentText();
    if (text.isEmpty())
        return;

    bool spaces = detectUsesSpaces(text);
    int width = detectTabWidth(text);

    if (spaces != m_insertSpaces || width != m_tabWidth) {
        m_insertSpaces = spaces;
        m_tabWidth = qBound(1, width, 16);
        updateTabStop();
        emit indentationChanged(spaces, m_tabWidth);
    }
}

// --- UI updates ------------------------------------------------------------

void Editor::updateTabStop()
{
    setTabStopDistance(m_tabWidth * fontMetrics().horizontalAdvance(QLatin1Char(' ')));
}

void Editor::updateLineNumberAreaWidth()
{
    const int lnWidth = m_showLineNumbers ? lineNumberAreaWidth() : 0;
    const int foldWidth = m_codeFolding ? kGutterFoldWidth : 0;
    const int total = lnWidth + foldWidth;
    setViewportMargins(total, 0, 0, 0);

    QRect cr = contentsRect();
    m_lineArea->setVisible(m_showLineNumbers);
    m_lineArea->setGeometry(QRect(cr.left(), cr.top(), lnWidth, cr.height()));
    m_foldMarker->setVisible(m_codeFolding);
    m_foldMarker->setGeometry(QRect(cr.left() + lnWidth, cr.top(), foldWidth, cr.height()));
}

void Editor::updateLineNumberArea(const QRect &rect, int dy)
{
    if (dy)
        m_lineArea->scroll(0, dy);
    else
        m_lineArea->update(0, rect.y(), m_lineArea->width(), rect.height());
    if (rect.contains(viewport()->rect()))
        updateLineNumberAreaWidth();
}

void Editor::resizeEvent(QResizeEvent *e)
{
    QPlainTextEdit::resizeEvent(e);
    QRect cr = contentsRect();
    const int lnWidth = m_showLineNumbers ? lineNumberAreaWidth() : 0;
    const int foldWidth = m_codeFolding ? kGutterFoldWidth : 0;
    m_lineArea->setGeometry(QRect(cr.left(), cr.top(), lnWidth, cr.height()));
    m_foldMarker->setGeometry(QRect(cr.left() + lnWidth, cr.top(), foldWidth, cr.height()));
}

void Editor::updateExtraSelections()
{
    QList<QTextEdit::ExtraSelection> sels;

    // Current line highlight
    if (m_highlightLine && !textCursor().hasSelection()) {
        QTextEdit::ExtraSelection s;
        s.format.setBackground(m_theme.currentLine);
        s.format.setProperty(QTextFormat::FullWidthSelection, true);
        s.cursor = textCursor();
        s.cursor.clearSelection();
        sels << s;
    }

    // Bracket matching
    if (m_bracketMatching && m_bracketMatch.matched) {
        QTextEdit::ExtraSelection s;
        s.format.setBackground(m_theme.matchBg);
        s.format.setProperty(QTextFormat::FullWidthSelection, false);
        s.cursor = m_bracketMatch.openCursor;
        sels << s;
        s.cursor = m_bracketMatch.closeCursor;
        sels << s;
    }

    // Search highlights
    if (m_searchRe.isValid() && !m_searchRe.pattern().isEmpty()) {
        const int limit = 2000;
        int count = 0;
        QTextBlock b = firstVisibleBlock();
        qreal top = blockBoundingGeometry(b).translated(contentOffset()).top();
        const int bottomY = viewport()->height();
        while (b.isValid() && top < bottomY && count < limit) {
            for (auto it = m_searchRe.globalMatch(b.text()); it.hasNext() && count < limit;) {
                const auto m = it.next();
                if (m.capturedLength() == 0)
                    continue;
                QTextEdit::ExtraSelection s;
                s.cursor = QTextCursor(b);
                s.cursor.setPosition(b.position() + int(m.capturedStart()));
                s.cursor.setPosition(b.position() + int(m.capturedEnd()), QTextCursor::KeepAnchor);
                s.format.setBackground(m_theme.matchBg);
                sels << s;
                ++count;
            }
            top += blockBoundingRect(b).height();
            b = b.next();
        }
    }

    // Multi-cursor selections
    if (m_multiCursorMode) {
        for (const QTextCursor &c : m_cursors) {
            if (!c.isNull() && c.hasSelection()) {
                QTextEdit::ExtraSelection s;
                s.cursor = c;
                s.format.setBackground(m_theme.selection);
                sels << s;
            }
        }
    }

    // Rulers
    if (m_rulersEnabled && !m_rulerColumns.isEmpty()) {
        sels.append(m_rulerSelections);
    }

    // Whitespace
    if (m_visibleWhitespace) {
        sels.append(m_whitespaceSelections);
    }

    setExtraSelections(sels);
}

void Editor::updateRulers()
{
    m_rulerSelections.clear();
    if (!m_rulersEnabled || m_rulerColumns.isEmpty())
        return;

    QColor rulerColor = m_theme.outline;
    rulerColor.setAlpha(40);

    for (int col : m_rulerColumns) {
        QTextEdit::ExtraSelection s;
        s.format.setBackground(rulerColor);
        s.format.setProperty(QTextFormat::FullWidthSelection, true);
        s.cursor = QTextCursor(document());
        s.cursor.movePosition(QTextCursor::Start);
        m_rulerSelections << s;
    }
}

void Editor::updateVisibleWhitespace()
{
    m_whitespaceSelections.clear();
    if (!m_visibleWhitespace)
        return;

    QColor wsColor = m_theme.onSurfaceVariant;
    wsColor.setAlpha(60);

    QTextBlock block = firstVisibleBlock();
    qreal top = blockBoundingGeometry(block).translated(contentOffset()).top();
    const int bottomY = viewport()->height();

    while (block.isValid() && top < bottomY) {
        QString text = block.text();
        for (int i = 0; i < text.length(); ++i) {
            QChar ch = text.at(i);
            if (ch == QLatin1Char(' ') || ch == QLatin1Char('\t')) {
                QTextEdit::ExtraSelection s;
                s.cursor = QTextCursor(block);
                s.cursor.setPosition(block.position() + i);
                s.cursor.setPosition(block.position() + i + 1, QTextCursor::KeepAnchor);
                s.format.setForeground(wsColor);
                s.format.setBackground(Qt::transparent);
                m_whitespaceSelections << s;
            }
        }
        top += blockBoundingRect(block).height();
        block = block.next();
    }
    updateExtraSelections();
}

void Editor::updateBracketHighlight()
{
    if (!m_bracketMatching) {
        m_bracketMatch = BracketMatcher::MatchResult();
        return;
    }

    m_bracketMatch = m_bracketMatcher->matchAt(textCursor());
    updateExtraSelections();
}

void Editor::recalculateFolds()
{
    m_foldRegions = computeFoldRegions();
    m_foldMap.clear();
    for (const FoldRegion &region : m_foldRegions) {
        for (int line = region.startLine; line <= region.endLine; ++line) {
            m_foldMap[line] = region;
        }
    }
    m_foldMarker->update();
    updateExtraSelections();
}

QVector<FoldRegion> Editor::computeFoldRegions() const
{
    QVector<FoldRegion> regions;
    QTextBlock block = document()->begin();
    int line = 0;
    QVector<std::pair<int, int>> stack; // line, indent level

    while (block.isValid()) {
        QString text = block.text().trimmed();
        if (!text.isEmpty()) {
            int indent = 0;
            QString orig = block.text();
            for (const QChar &ch : orig) {
                if (ch == QLatin1Char(' '))
                    ++indent;
                else if (ch == QLatin1Char('\t'))
                    indent += m_tabWidth;
                else
                    break;
            }
            indent /= m_tabWidth;

            // Check for fold start patterns
            bool isFoldStart = false;
            QString placeholder;
            Syntax syn = syntax();

            if (text.endsWith(QLatin1Char('{')) ||
                text.endsWith(QLatin1Char('[')) ||
                (syn == Syntax::Python && text.endsWith(QLatin1Char(':'))) ||
                (syn == Syntax::Html && text.startsWith(QLatin1Char('<')) && !text.endsWith(QLatin1Char('/')) && !text.contains(QLatin1String("/>")))) {
                isFoldStart = true;
                placeholder = text.left(30) + QStringLiteral(" …");
            }

            if (isFoldStart) {
                stack.append({line, indent});
            } else {
                // Check if we should close folds
                while (!stack.isEmpty() && stack.last().second >= indent) {
                    int startLine = stack.last().first;
                    if (startLine < line) {
                        FoldRegion region;
                        region.startLine = startLine;
                        region.endLine = line - 1;
                        region.folded = false;
                        region.placeholder = m_foldMap.value(startLine).placeholder;
                        regions.append(region);
                    }
                    stack.removeLast();
                }
            }
        }
        block = block.next();
        ++line;
    }

    // Close remaining
    for (const auto &pair : stack) {
        if (pair.first < line - 1) {
            FoldRegion region;
            region.startLine = pair.first;
            region.endLine = line - 1;
            region.folded = false;
            region.placeholder = m_foldMap.value(pair.first).placeholder;
            regions.append(region);
        }
    }

    // Preserve folded state from previous computation
    for (FoldRegion &region : regions) {
        if (m_foldMap.contains(region.startLine)) {
            region.folded = m_foldMap[region.startLine].folded;
            if (region.placeholder.isEmpty())
                region.placeholder = m_foldMap[region.startLine].placeholder;
        }
    }

    return regions;
}

void Editor::setBlockRangeVisible(int startLine, int endLine, bool visible)
{
    if (startLine > endLine)
        return;

    QTextBlock block = document()->findBlockByNumber(startLine);
    for (int i = startLine; i <= endLine && block.isValid(); ++i) {
        block.setVisible(visible);
        if (block.layout())
            block.setLineCount(visible ? qMax(1, block.layout()->lineCount()) : 0);
        block = block.next();
    }

    document()->markContentsDirty(
        document()->findBlockByNumber(startLine).position(),
        document()->findBlockByNumber(qMin(endLine, blockCount() - 1)).position()
            - document()->findBlockByNumber(startLine).position() + 1);
    viewport()->update();
    m_lineArea->update();
    m_foldMarker->update();
}

void Editor::foldAtLine(int line)
{
    if (m_foldMap.contains(line)) {
        FoldRegion &region = m_foldMap[line];
        if (!region.folded) {
            region.folded = true;
            setBlockRangeVisible(region.startLine + 1, region.endLine, false);
            m_foldMarker->update();
        }
    }
}

void Editor::unfoldAtLine(int line)
{
    if (m_foldMap.contains(line)) {
        FoldRegion &region = m_foldMap[line];
        if (region.folded) {
            region.folded = false;
            setBlockRangeVisible(region.startLine + 1, region.endLine, true);
            m_foldMarker->update();
        }
    }
}

void Editor::toggleFoldAtLine(int line)
{
    if (m_foldMap.contains(line)) {
        if (m_foldMap[line].folded)
            unfoldAtLine(line);
        else
            foldAtLine(line);
    }
}

void Editor::foldAll()
{
    for (const FoldRegion &region : m_foldRegions) {
        foldAtLine(region.startLine);
    }
}

void Editor::unfoldAll()
{
    for (const FoldRegion &region : m_foldRegions) {
        unfoldAtLine(region.startLine);
    }
}

void Editor::updateBookmarkMarkers()
{
    // Bookmarks are drawn in LineNumberArea
    m_lineArea->update();
}

// --- input handling --------------------------------------------------------

void Editor::keyPressEvent(QKeyEvent *e)
{
    const Qt::KeyboardModifiers mods = e->modifiers();
    const bool ctrl = mods & Qt::ControlModifier;
    const bool shift = mods & Qt::ShiftModifier;
    const bool alt = mods & Qt::AltModifier;

    // Handle multi-cursor keys first
    if (ctrl && alt && (e->key() == Qt::Key_Up || e->key() == Qt::Key_Down)) {
        if (e->key() == Qt::Key_Up)
            addCursorAbove();
        else
            addCursorBelow();
        e->accept();
        return;
    }

    if (ctrl && e->key() == Qt::Key_D) {
        if (shift) {
            duplicateLine();
        } else {
            selectNextOccurrence();
        }
        e->accept();
        return;
    }

    if (ctrl && e->key() == Qt::Key_K) {
        // Ctrl+K followed by Ctrl+D to skip
        // Would need a state machine
        e->accept();
        return;
    }

    if (ctrl && e->key() == Qt::Key_L && shift) {
        splitSelectionIntoLines();
        e->accept();
        return;
    }

    if (e->key() == Qt::Key_Escape) {
        if (m_multiCursorMode) {
            clearMultiCursor();
            e->accept();
            return;
        }
        if (m_snippetMode) {
            cancelSnippet();
            e->accept();
            return;
        }
    }

    if (ctrl && shift && e->key() == Qt::Key_Slash) {
        toggleBlockComment();
        e->accept();
        return;
    }

    if (ctrl && e->key() == Qt::Key_Slash) {
        toggleComment();
        e->accept();
        return;
    }

    if (ctrl && shift && e->key() == Qt::Key_Enter) {
        insertLineAbove();
        e->accept();
        return;
    }

    if (ctrl && e->key() == Qt::Key_Enter) {
        insertLineBelow();
        e->accept();
        return;
    }

    if (ctrl && e->key() == Qt::Key_J) {
        joinLines();
        e->accept();
        return;
    }

    if (ctrl && shift && e->key() == Qt::Key_K) {
        deleteLine();
        e->accept();
        return;
    }

    if (alt && (e->key() == Qt::Key_Up || e->key() == Qt::Key_Down)) {
        moveLines(e->key() == Qt::Key_Up ? -1 : 1);
        e->accept();
        return;
    }

    // Default handling for typing, etc.
    const bool plain = !(ctrl || alt || mods & Qt::MetaModifier);

    if (!isReadOnly()) {
        if (e->key() == Qt::Key_Tab && plain) {
            handleTab();
            return;
        }
        if (e->key() == Qt::Key_Backtab) {
            indentLines(false);
            return;
        }
        if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && plain) {
            handleEnter();
            return;
        }
        if (e->key() == Qt::Key_Backspace && plain && m_insertSpaces && handleBackspace())
            return;

        // Auto-close brackets/quotes
        if (m_autoCloseBrackets && plain && (e->key() == Qt::Key_ParenLeft || e->key() == Qt::Key_BracketLeft ||
                                             e->key() == Qt::Key_BraceLeft || e->key() == Qt::Key_Less ||
                                             e->key() == Qt::Key_Apostrophe || e->key() == Qt::Key_QuoteDbl ||
                                             e->key() == Qt::Key_QuoteLeft)) {
            applyAutoClose(e->text().at(0));
            return;
        }
    }

    if (e->key() == Qt::Key_Home && !(mods & Qt::ControlModifier) && lineWrapMode() == QPlainTextEdit::NoWrap) {
        smartHome(mods & Qt::ShiftModifier);
        return;
    }

    QPlainTextEdit::keyPressEvent(e);
}

void Editor::applyAutoClose(QChar open)
{
    QTextCursor c = textCursor();
    if (c.hasSelection()) {
        // Surround selection
        QChar close = BracketMatcher::closingChar(open);
        if (close.isNull()) {
            // Quote
            close = open;
        }
        c.beginEditBlock();
        QString sel = c.selectedText();
        c.insertText(QString(open) + sel + close);
        c.endEditBlock();
        setTextCursor(c);
    } else {
        // Insert pair
        QChar close = BracketMatcher::closingChar(open);
        if (close.isNull()) {
            // Quote - check if next char is same quote
            int pos = c.position();
            QTextBlock block = c.block();
            QString text = block.text();
            if (pos < text.length() && text.at(pos) == open) {
                c.movePosition(QTextCursor::Right);
                return;
            }
            close = open;
        }
        c.beginEditBlock();
        c.insertText(QString(open) + close);
        c.movePosition(QTextCursor::Left);
        c.endEditBlock();
        setTextCursor(c);
    }
}

bool Editor::handleBackspace()
{
    QTextCursor c = textCursor();
    if (c.hasSelection())
        return false;

    // Check for auto-close pair
    if (m_autoCloseBrackets) {
        int pos = c.position();
        if (pos > 0) {
            QTextBlock block = c.block();
            QString text = block.text();
            if (pos <= text.length()) {
                QChar prev = text.at(pos - 1);
                if (BracketMatcher::isOpeningBracket(prev) || BracketMatcher::isQuote(prev)) {
                    QChar next = (pos < text.length()) ? text.at(pos) : QChar();
                    QChar expectedClose = BracketMatcher::closingChar(prev);
                    if (expectedClose.isNull() && BracketMatcher::isQuote(prev))
                        expectedClose = prev;
                    if (next == expectedClose) {
                        // Delete both
                        c.setPosition(pos - 1);
                        c.setPosition(pos + 1, QTextCursor::KeepAnchor);
                        c.removeSelectedText();
                        setTextCursor(c);
                        return true;
                    }
                }
            }
        }
    }

    // Smart backspace for indentation
    if (m_insertSpaces) {
        int col = c.positionInBlock();
        if (col < 2)
            return false;
        QString left = c.block().text().left(col);
        for (const QChar &ch : left) {
            if (ch != QLatin1Char(' '))
                return false;
        }
        int n = col % m_tabWidth;
        if (n == 0)
            n = m_tabWidth;
        if (n < 2)
            return false;
        c.setPosition(c.position() - n, QTextCursor::KeepAnchor);
        c.removeSelectedText();
        setTextCursor(c);
        return true;
    }
    return false;
}

// --- mouse handling for multi-cursor ---------------------------------------

void Editor::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        if (e->modifiers() & Qt::ControlModifier) {
            // Add cursor at click position
            addCursorAt(e->pos());
            e->accept();
            return;
        } else if (e->modifiers() & Qt::AltModifier) {
            // Start rectangular selection
            m_selectingRect = true;
            m_rectSelectStart = e->pos();
            e->accept();
            return;
        }
    }
    QPlainTextEdit::mousePressEvent(e);
}

void Editor::mouseMoveEvent(QMouseEvent *e)
{
    if (m_selectingRect && (e->buttons() & Qt::LeftButton)) {
        // Update rectangular selection
        QPoint start = m_rectSelectStart;
        QPoint end = e->pos();

        int startLine = cursorForPosition(start).blockNumber();
        int endLine = cursorForPosition(end).blockNumber();
        int startCol = cursorForPosition(start).positionInBlock();
        int endCol = cursorForPosition(end).positionInBlock();

        if (startLine > endLine) std::swap(startLine, endLine);
        if (startCol > endCol) std::swap(startCol, endCol);

        m_cursors.clear();
        for (int line = startLine; line <= endLine; ++line) {
            QTextBlock block = document()->findBlockByNumber(line);
            QTextCursor c(block);
            c.setPosition(block.position() + startCol);
            c.setPosition(block.position() + qMin(endCol, block.length() - 1), QTextCursor::KeepAnchor);
            m_cursors.append(c);
        }
        m_multiCursorMode = true;
        updateExtraSelections();
        emit multiCursorChanged();
        e->accept();
        return;
    }
    QPlainTextEdit::mouseMoveEvent(e);
}

void Editor::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_selectingRect && e->button() == Qt::LeftButton) {
        m_selectingRect = false;
        e->accept();
        return;
    }
    QPlainTextEdit::mouseReleaseEvent(e);
}

// --- painting --------------------------------------------------------------

void Editor::paintEvent(QPaintEvent *e)
{
    QPlainTextEdit::paintEvent(e);

    // Draw rulers on top
    if (m_rulersEnabled && !m_rulerColumns.isEmpty()) {
        QPainter p(viewport());
        QColor rulerColor = m_theme.outline;
        rulerColor.setAlpha(40);

        QFontMetrics fm(font());
        int charWidth = fm.horizontalAdvance(QLatin1Char(' '));

        for (int col : m_rulerColumns) {
            int x = col * charWidth - horizontalScrollBar()->value();
            if (x >= 0 && x <= viewport()->width()) {
                p.setPen(QPen(rulerColor, 1, Qt::DotLine));
                p.drawLine(x, 0, x, viewport()->height());
            }
        }
    }
}

void Editor::drawRulers(QPainter &painter)
{
    if (!m_rulersEnabled || m_rulerColumns.isEmpty())
        return;

    QColor rulerColor = m_theme.outline;
    rulerColor.setAlpha(40);
    QFontMetrics fm(font());
    int charWidth = fm.horizontalAdvance(QLatin1Char(' '));

    for (int col : m_rulerColumns) {
        int x = col * charWidth - horizontalScrollBar()->value();
        if (x >= 0 && x <= viewport()->width()) {
            painter.setPen(QPen(rulerColor, 1, Qt::DotLine));
            painter.drawLine(x, 0, x, viewport()->height());
        }
    }
}

// --- context menu ----------------------------------------------------------

void Editor::contextMenuEvent(QContextMenuEvent *e)
{
    QMenu menu(this);
    const bool hasSel = textCursor().hasSelection();

    QAction *undoA = menu.addAction(TR("Undo"));
    undoA->setEnabled(document()->isUndoAvailable());
    connect(undoA, &QAction::triggered, this, &QPlainTextEdit::undo);

    QAction *redoA = menu.addAction(TR("Redo"));
    redoA->setEnabled(document()->isRedoAvailable());
    connect(redoA, &QAction::triggered, this, &QPlainTextEdit::redo);
    menu.addSeparator();

    QAction *cutA = menu.addAction(TR("Cut"));
    cutA->setEnabled(hasSel && !isReadOnly());
    connect(cutA, &QAction::triggered, this, &QPlainTextEdit::cut);

    QAction *copyA = menu.addAction(TR("Copy"));
    copyA->setEnabled(hasSel);
    connect(copyA, &QAction::triggered, this, &QPlainTextEdit::copy);

    QAction *pasteA = menu.addAction(TR("Paste"));
    pasteA->setEnabled(canPaste());
    connect(pasteA, &QAction::triggered, this, &QPlainTextEdit::paste);

    QAction *delA = menu.addAction(TR("Delete"));
    delA->setEnabled(hasSel && !isReadOnly());
    connect(delA, &QAction::triggered, this, [this] { textCursor().removeSelectedText(); });

    menu.addSeparator();

    QAction *selectAllA = menu.addAction(TR("Select All"));
    connect(selectAllA, &QAction::triggered, this, &QPlainTextEdit::selectAll);

    menu.exec(e->globalPos());
}

// --- macros ----------------------------------------------------------------

void Editor::trimTrailingWhitespace()
{
    if (isReadOnly())
        return;
    QTextCursor c(document());
    c.beginEditBlock();
    for (QTextBlock block = document()->begin(); block.isValid(); block = block.next()) {
        QString text = block.text();
        QString trimmed = text.trimmed();
        if (text != trimmed) {
            QTextCursor bc(block);
            bc.select(QTextCursor::LineUnderCursor);
            bc.insertText(trimmed);
        }
    }
    c.endEditBlock();
}

void Editor::titleCaseSelection()
{
    if (isReadOnly())
        return;
    QTextCursor c = textCursor();
    if (!c.hasSelection())
        return;
    QString text = c.selectedText();
    // Simple title case: capitalize first letter of each word
    bool newWord = true;
    QString result;
    for (QChar ch : text) {
        if (ch.isLetter()) {
            if (newWord) {
                result += ch.toUpper();
                newWord = false;
            } else {
                result += ch.toLower();
            }
        } else {
            result += ch;
            newWord = !ch.isLetterOrNumber();
        }
    }
    c.insertText(result);
    setTextCursor(c);
}

void Editor::focusInEvent(QFocusEvent *e)
{
    QPlainTextEdit::focusInEvent(e);
    if (m_multiCursorMode) {
        // Restore multi-cursor selections
        updateExtraSelections();
    }
}

void Editor::focusOutEvent(QFocusEvent *e)
{
    QPlainTextEdit::focusOutEvent(e);
}

void Editor::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        if (e->angleDelta().y() > 0)
            zoomIn(1);
        else if (e->angleDelta().y() < 0)
            zoomOut(1);
        e->accept();
        return;
    }
    QPlainTextEdit::wheelEvent(e);
}

void Editor::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::FontChange) {
        // Keep the gutter and fold strip on the same zoom/font as the editor.
        m_lineArea->setFont(font());
        m_foldMarker->setFont(font());
        updateLineNumberAreaWidth();
        m_lineArea->update();
        m_foldMarker->update();
    }
    QPlainTextEdit::changeEvent(e);
}

bool Editor::canInsertFromMimeData(const QMimeData *source) const
{
    return QPlainTextEdit::canInsertFromMimeData(source);
}

void Editor::insertFromMimeData(const QMimeData *source)
{
    QPlainTextEdit::insertFromMimeData(source);
}

QString Editor::getLineText(int line) const
{
    if (line < 1 || line > document()->blockCount())
        return QString();
    QTextBlock block = document()->findBlockByNumber(line - 1);
    return block.text();
}

// --- missing editor methods --------------------------------------------------

int Editor::lineNumberAreaWidth() const
{
    const int digits = qMax(2, QString::number(qMax(1, blockCount())).size());
    const int digitWidth = fontMetrics().horizontalAdvance(QLatin1Char('9'));
    // 6px padding each side + bookmark column + digits (minimum 2).
    return kGutterPadding * 2 + kGutterBookmarkWidth + digitWidth * digits;
}

void Editor::lineNumberAreaPaintEvent(QPaintEvent *event)
{
    QPainter painter(m_lineArea);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.fillRect(event->rect(), m_theme.gutterBackground);

    const int numberLeft = kGutterPadding + kGutterBookmarkWidth;
    const int numberWidth = m_lineArea->width() - numberLeft - kGutterPadding;

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            const int rowHeight = qMax(1, bottom - top);

            if (m_bookmarks.contains(blockNumber)) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(m_theme.primary);
                const int dot = 5;
                const QRect dotRect(kGutterPadding + (kGutterBookmarkWidth - dot) / 2,
                                    top + (rowHeight - dot) / 2, dot, dot);
                painter.drawRoundedRect(dotRect, 2, 2);
            }

            const QString number = QString::number(blockNumber + 1);
            const bool isCurrentLine = (blockNumber == textCursor().blockNumber());
            painter.setPen(isCurrentLine ? m_theme.gutterForegroundActive : m_theme.gutterForeground);
            painter.drawText(QRect(numberLeft, top, qMax(0, numberWidth), rowHeight),
                             Qt::AlignRight | Qt::AlignVCenter, number);
        }

        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++blockNumber;
    }
}

QTextCursor Editor::linesCursor() const
{
    QTextCursor cursor = textCursor();
    cursor.select(QTextCursor::LineUnderCursor);
    return cursor;
}

void Editor::handleTab()
{
    if (textCursor().hasSelection()) {
        indentLines(true);
    } else {
        if (m_insertSpaces) {
            int spaces = m_tabWidth - (textCursor().positionInBlock() % m_tabWidth);
            textCursor().insertText(QString(spaces, QChar(' ')));
        } else {
            textCursor().insertText(QChar('\t'));
        }
    }
}

void Editor::handleEnter()
{
    QTextCursor cursor = textCursor();
    QString lineText = cursor.block().text();
    int indent = 0;
    for (QChar ch : lineText) {
        if (ch == QChar(' ') || ch == QChar('\t'))
            ++indent;
        else
            break;
    }

    // Brace expansion: "{}" with the caret between the two braces.
    bool braceExpand = (lineText == QLatin1String("{}")) && (cursor.positionInBlock() == 1);

    cursor.insertBlock();
    if (braceExpand) {
        if (m_insertSpaces)
            cursor.insertText(QString(m_tabWidth, QChar(' ')));
        else
            cursor.insertText(QChar('\t'));
        cursor.insertBlock(); // split off the trailing "}"
        // Place caret on the indented line, after the indentation.
        cursor.movePosition(QTextCursor::PreviousBlock);
        cursor.movePosition(QTextCursor::EndOfBlock);
    } else {
        int extraIndent = 0;
        if (!lineText.isEmpty() && lineText.endsWith(QLatin1Char('{')))
            extraIndent = m_insertSpaces ? m_tabWidth : 1;
        int totalIndent = indent + extraIndent;
        if (totalIndent > 0) {
            if (m_insertSpaces)
                cursor.insertText(QString(totalIndent, QChar(' ')));
            else
                cursor.insertText(QString(totalIndent, QChar('\t')));
        }
    }
    setTextCursor(cursor);
}

void Editor::smartHome(bool select)
{
    QTextCursor cursor = textCursor();
    int posInBlock = cursor.positionInBlock();
    QString lineText = cursor.block().text();
    int firstNonSpace = 0;
    for (QChar ch : lineText) {
        if (ch == QChar(' ') || ch == QChar('\t'))
            ++firstNonSpace;
        else
            break;
    }

    if (posInBlock == firstNonSpace || posInBlock == 0) {
        cursor.movePosition(select ? QTextCursor::StartOfLine : QTextCursor::StartOfLine,
                            select ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
    } else {
        cursor.movePosition(select ? QTextCursor::StartOfLine : QTextCursor::StartOfLine,
                            select ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
        cursor.movePosition(QTextCursor::Right, select ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor, firstNonSpace);
    }
    setTextCursor(cursor);
}

void Editor::indentLines(bool indent)
{
    if (isReadOnly())
        return;
    QTextCursor cursor = textCursor();
    int startLine = cursor.blockNumber();
    int endLine = cursor.blockNumber();
    if (cursor.hasSelection()) {
        int selStart = cursor.selectionStart();
        int selEnd = cursor.selectionEnd();
        QTextCursor startCursor(document());
        startCursor.setPosition(selStart);
        QTextCursor endCursor(document());
        endCursor.setPosition(selEnd);
        startLine = startCursor.blockNumber();
        endLine = endCursor.blockNumber();
    }

    cursor.beginEditBlock();
    for (int i = startLine; i <= endLine; ++i) {
        QTextBlock block = document()->findBlockByNumber(i);
        QTextCursor bc(block);
        bc.movePosition(QTextCursor::StartOfLine);
        if (indent) {
            if (m_insertSpaces)
                bc.insertText(QString(m_tabWidth, QChar(' ')));
            else
                bc.insertText(QChar('\t'));
        } else {
            QTextCursor lineCursor(block);
            lineCursor.movePosition(QTextCursor::StartOfLine);
            lineCursor.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, m_tabWidth);
            QString selected = lineCursor.selectedText();
            if (selected.count(QChar(' ')) >= m_tabWidth || selected.contains(QChar('\t')))
                lineCursor.removeSelectedText();
        }
    }
    cursor.endEditBlock();
}

void Editor::moveLines(int direction)
{
    if (isReadOnly())
        return;
    QTextCursor cursor = textCursor();
    int startLine = cursor.blockNumber();
    int endLine = cursor.blockNumber();
    if (cursor.hasSelection()) {
        int selStart = cursor.selectionStart();
        int selEnd = cursor.selectionEnd();
        QTextCursor startCursor(document());
        startCursor.setPosition(selStart);
        QTextCursor endCursor(document());
        endCursor.setPosition(selEnd);
        startLine = startCursor.blockNumber();
        endLine = endCursor.blockNumber();
    }

    if (direction < 0 && startLine == 0)
        return;
    if (direction > 0 && endLine >= blockCount() - 1)
        return;

    int insertPos = startLine + direction;
    if (insertPos < 0)
        insertPos = 0;

    // Collect line texts before removal
    QStringList lines;
    for (int i = startLine; i <= endLine; ++i)
        lines << document()->findBlockByNumber(i).text();

    cursor.beginEditBlock();

    // Remove lines from bottom to top to avoid index shifting.
    // Select the entire block (including its newline separator) so the block
    // is removed entirely instead of leaving an empty paragraph behind.
    for (int i = endLine; i >= startLine; --i) {
        QTextBlock block = document()->findBlockByNumber(i);
        QTextCursor bc(document());
        bc.setPosition(block.position());
        bc.setPosition(block.position() + block.length(), QTextCursor::KeepAnchor);
        bc.removeSelectedText();
    }

    // Insert at target position (clamped to block count)
    int blockCnt = blockCount();
    if (insertPos > blockCnt)
        insertPos = blockCnt;
    QTextBlock targetBlock = (insertPos < blockCnt) ? document()->findBlockByNumber(insertPos) : QTextBlock();
    QTextCursor tc(targetBlock);
    if (targetBlock.isValid())
        tc.movePosition(QTextCursor::StartOfLine);
    else
        tc.movePosition(QTextCursor::End);
    for (const QString &text : lines) {
        tc.insertText(text + QChar('\n'));
    }

    // Place caret on the first moved line so repeated up/down moves work.
    QTextBlock movedBlock = document()->findBlockByNumber(insertPos);
    if (movedBlock.isValid()) {
        QTextCursor nc(movedBlock);
        nc.movePosition(QTextCursor::StartOfLine);
        setTextCursor(nc);
    }

    cursor.endEditBlock();
}

void Editor::deleteLine()
{
    if (isReadOnly())
        return;
    QTextCursor cursor = textCursor();
    const int line = cursor.blockNumber();
    QTextBlock block = document()->findBlockByNumber(line);
    if (!block.isValid())
        return;

    QTextCursor bc(document());
    if (block.next().isValid()) {
        bc.setPosition(block.position());
        bc.setPosition(block.position() + block.text().length() + 1,
                       QTextCursor::KeepAnchor);
    } else if (line > 0) {
        const int start = block.position() - 1;
        const int end = block.position() + block.text().length();
        bc.setPosition(start);
        bc.setPosition(end, QTextCursor::KeepAnchor);
    } else {
        bc.setPosition(block.position());
        bc.setPosition(block.position() + block.text().length());
    }
    bc.removeSelectedText();

    QTextBlock newBlock = document()->findBlockByNumber(line);
    if (!newBlock.isValid())
        newBlock = document()->lastBlock();
    if (newBlock.isValid()) {
        QTextCursor nc(newBlock);
        nc.movePosition(QTextCursor::StartOfLine);
        setTextCursor(nc);
    }
}

void Editor::duplicateLine()
{
    if (isReadOnly())
        return;
    QTextCursor cursor = textCursor();
    int line = cursor.blockNumber();
    QTextBlock block = document()->findBlockByNumber(line);
    QString text = block.text();
    QTextCursor bc(block);
    bc.movePosition(QTextCursor::EndOfLine);
    bc.insertBlock();
    bc.insertText(text);
}

void Editor::moveLinesUp()
{
    moveLines(-1);
}

void Editor::moveLinesDown()
{
    moveLines(1);
}

void Editor::toUpperCase()
{
    if (isReadOnly())
        return;
    QTextCursor cursor = textCursor();
    if (!cursor.hasSelection())
        return;
    int selStart = cursor.selectionStart();
    int selEnd = cursor.selectionEnd();
    cursor.insertText(cursor.selectedText().toUpper());
    cursor.setPosition(selStart);
    cursor.setPosition(selEnd, QTextCursor::KeepAnchor);
    setTextCursor(cursor);
}

void Editor::toLowerCase()
{
    if (isReadOnly())
        return;
    QTextCursor cursor = textCursor();
    if (!cursor.hasSelection())
        return;
    int selStart = cursor.selectionStart();
    int selEnd = cursor.selectionEnd();
    cursor.insertText(cursor.selectedText().toLower());
    cursor.setPosition(selStart);
    cursor.setPosition(selEnd, QTextCursor::KeepAnchor);
    setTextCursor(cursor);
}

void Editor::sortLines()
{
    if (isReadOnly())
        return;
    QTextCursor cursor = textCursor();
    int startLine, endLine;
    if (cursor.hasSelection()) {
        int selStart = cursor.selectionStart();
        int selEnd = cursor.selectionEnd();
        QTextCursor startCursor(document());
        startCursor.setPosition(selStart);
        QTextCursor endCursor(document());
        endCursor.setPosition(selEnd);
        startLine = startCursor.blockNumber();
        endLine = endCursor.blockNumber();
    } else {
        startLine = 0;
        endLine = document()->blockCount() - 1;
    }

    QStringList lines;
    for (int i = startLine; i <= endLine; ++i)
        lines << document()->findBlockByNumber(i).text();
    std::sort(lines.begin(), lines.end());

    QTextBlock firstBlock = document()->findBlockByNumber(startLine);
    QTextBlock lastBlock = document()->findBlockByNumber(endLine);
    if (!firstBlock.isValid() || !lastBlock.isValid())
        return;

    cursor.beginEditBlock();
    cursor.setPosition(firstBlock.position());
    cursor.setPosition(lastBlock.position() + lastBlock.text().length(),
                      QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    cursor.insertText(lines.join(QChar('\n')));
    cursor.setPosition(firstBlock.position());
    cursor.endEditBlock();
}

#include "editor.moc"