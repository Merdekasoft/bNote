#pragma once

#include "bracketmatcher.h"
#include "fileio.h"
#include "highlighter.h"
#include "thememanager.h"
#include "theme.h"

#include <QDateTime>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QTextBlock>
#include <QVector>

struct SearchOptions {
    QString text;
    QString replacement;
    bool matchCase = false;
    bool wholeWord = false;
    bool regex = false;

    QRegularExpression expression() const;
};

struct FoldRegion {
    int startLine = 0;
    int endLine = 0;
    bool folded = false;
    QString placeholder;
};

struct CursorState {
    QTextCursor cursor;
    int selectionStart = 0;
    int selectionEnd = 0;
};

class Editor;
class LineNumberArea;
class FoldMarker;

class Editor : public QPlainTextEdit
{
    Q_OBJECT
public:
    explicit Editor(QWidget *parent = nullptr);
    ~Editor() override;

    // --- document metadata ---
    QString filePath;
    int untitledIndex = 0;
    Encoding encoding = Encoding::Utf8;
    LineEnding lineEnding = LineEnding::LF;
    QDateTime knownMtime;

    QString documentText() const;

    // --- appearance / behaviour ---
    void applyTheme(const Theme &t);
    void setShowLineNumbers(bool on);
    void setHighlightCurrentLine(bool on);
    void setWrap(bool on);
    void setTabWidth(int width);
    void setInsertSpaces(bool on);
    void setAutoIndent(bool on);
    void setAutoCloseBrackets(bool on);
    void setBracketMatching(bool on);
    void setVisibleWhitespace(bool on);
    void setCodeFolding(bool on);
    void setRulersEnabled(bool on);
    void setRulerColumns(const QList<int> &columns);
    void setMinimapEnabled(bool on);
    Syntax syntax() const;
    void setSyntax(Syntax s);

    // --- indentation ---
    void detectIndentation();
    void convertIndentation(bool toSpaces);
    void reindentDocument();
    QString indentationInfo() const;

    // --- line operations ---
    void insertLineAbove();
    void insertLineBelow();
    void joinLines();
    void toggleComment();
    void toggleBlockComment();

    // --- search ---
    bool find(const SearchOptions &opts, bool backward, bool wrap = true);
    bool replaceCurrent(const SearchOptions &opts);
    int replaceAll(const SearchOptions &opts);
    void searchStats(const SearchOptions &opts, int &index, int &total) const;
    void setSearchHighlight(const SearchOptions &opts);
    void goToLine(int line);

    // --- multi-cursor ---
    void addCursorAbove();
    void addCursorBelow();
    void addCursorAt(const QPoint &pos);
    void selectNextOccurrence();
    void skipNextOccurrence();
    void selectAllOccurrences();
    void splitSelectionIntoLines();
    void clearMultiCursor();
    bool hasMultipleCursors() const;
    QList<QTextCursor> allCursors() const;

    // --- bookmarks ---
    void toggleBookmark();
    void nextBookmark();
    void prevBookmark();
    void clearBookmarks();
    QList<int> bookmarkedLines() const;

    // --- snippets ---
    void expandSnippet(const QString &trigger);
    bool hasActiveSnippet() const;
    void cancelSnippet();

    // --- macros ---
    void startMacroRecording(const QString &name);
    void stopMacroRecording();
    void playMacro(const QString &name);

    int currentLine() const { return textCursor().blockNumber() + 1; }
    int currentColumn() const { return textCursor().positionInBlock() + 1; }
    QString getLineText(int line) const;

    // --- indentation detection ---
    static QString detectIndentStyle(const QString &text);
    static bool detectUsesSpaces(const QString &text);
    static int detectTabWidth(const QString &text);

public slots:
    void deleteLine();
    void duplicateLine();
    void moveLinesUp();
    void moveLinesDown();
    void toUpperCase();
    void toLowerCase();
    void sortLines();
    void trimTrailingWhitespace();
    void titleCaseSelection();

signals:
    void zoomRequested(int direction);
    void filesDropped(const QStringList &paths);
    void cursorPositionChangedEx(const QTextCursor &cursor);
    void multiCursorChanged();
    void indentationChanged(bool usesSpaces, int tabWidth);
    void bookmarkToggled(int line);

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void changeEvent(QEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    bool canInsertFromMimeData(const QMimeData *source) const override;
    void insertFromMimeData(const QMimeData *source) override;
    void focusInEvent(QFocusEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;

private:
    friend class LineNumberArea;
    friend class FoldMarker;

    // --- UI components ---
    int lineNumberAreaWidth() const;
    void lineNumberAreaPaintEvent(QPaintEvent *event);
    void updateLineNumberAreaWidth();
    void updateLineNumberArea(const QRect &rect, int dy);
    void updateExtraSelections();
    void updateTabStop();
    void updateRulers();
    void updateFoldMarkers();
    void updateWhitespaceVisibility();

    // --- text operations ---
    QString indentUnit() const;
    QTextCursor linesCursor() const;
    void handleTab();
    void handleEnter();
    bool handleBackspace();
    void smartHome(bool select);
    void indentLines(bool indent);
    void moveLines(int direction);
    void transformSelection(bool upper);
    void applyAutoClose(QChar typed);
    void handleAutoCloseBackspace();
    void updateBracketHighlight();
    void updateVisibleWhitespace();

    // --- multi-cursor ---
    void addCursor(const QTextCursor &cursor);
    void removeCursor(int index);
    void mergeCursors();
    void normalizeCursors();
    QList<QTextCursor> getAllCursors() const;
    void applyToAllCursors(std::function<void(QTextCursor &)> fn);
    void ensureSingleCursor();

    // --- code folding ---
    void recalculateFolds();
    void setBlockRangeVisible(int startLine, int endLine, bool visible);
    void foldAtLine(int line);
    void unfoldAtLine(int line);
    void toggleFoldAtLine(int line);
    void foldAll();
    void unfoldAll();
    QVector<FoldRegion> computeFoldRegions() const;

    // --- indentation detection ---
    void updateIndentationFromText();

    // --- bookmarks ---
    void updateBookmarkMarkers();

    // --- snippets ---
    void enterSnippetMode(const QString &content);
    void nextSnippetPlaceholder();

    // --- rulers ---
    void drawRulers(QPainter &painter);

    // --- members ---
    LineNumberArea *m_lineArea = nullptr;
    FoldMarker *m_foldMarker = nullptr;
    SyntaxHighlighter *m_highlighter = nullptr;
    BracketMatcher *m_bracketMatcher = nullptr;

    Theme m_theme = themeManager().theme();
    bool m_showLineNumbers = true;
    bool m_highlightLine = true;
    bool m_insertSpaces = true;
    bool m_autoIndent = true;
    bool m_autoCloseBrackets = true;
    bool m_bracketMatching = true;
    bool m_visibleWhitespace = false;
    bool m_codeFolding = true;
    bool m_rulersEnabled = false;
    int m_tabWidth = 4;
    QList<int> m_rulerColumns;
    QRegularExpression m_searchRe;
    QList<QTextEdit::ExtraSelection> m_rulerSelections;
    QList<QTextEdit::ExtraSelection> m_whitespaceSelections;

    // Multi-cursor
    QList<QTextCursor> m_cursors;
    QTextCursor m_primaryCursor;
    bool m_multiCursorMode = false;
    bool m_selectingRect = false;
    QPoint m_rectSelectStart;

    // Code folding
    QVector<FoldRegion> m_foldRegions;
    QMap<int, FoldRegion> m_foldMap; // line -> region

    // Bracket matching
    BracketMatcher::MatchResult m_bracketMatch;

    // Bookmarks
    QSet<int> m_bookmarks;

    // Snippets
    bool m_snippetMode = false;
    int m_snippetPlaceholder = 0;
    QList<QTextCursor> m_snippetPlaceholders;

    // Macros
    class MacroRecorder *m_macroRecorder = nullptr;
    class MacroPlayer *m_macroPlayer = nullptr;
    bool m_recordingMacro = false;
    QList<QPair<int, QString>> m_macroActions; // action type, data
};