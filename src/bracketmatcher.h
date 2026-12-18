#pragma once

#include <QObject>
#include <QTextCursor>
#include <QTextDocument>

class BracketMatcher : public QObject
{
    Q_OBJECT
public:
    explicit BracketMatcher(QTextDocument *doc, QObject *parent = nullptr);

    struct MatchResult {
        bool matched = false;
        QTextCursor openCursor;
        QTextCursor closeCursor;
        QChar openChar;
        QChar closeChar;
    };

    MatchResult matchAt(const QTextCursor &cursor) const;
    MatchResult matchAt(int position) const;

    // Auto-close behavior
    static QChar closingChar(QChar open);
    static bool isOpeningBracket(QChar c);
    static bool isClosingBracket(QChar c);
    static bool isQuote(QChar c);

signals:
    void matchFound(const MatchResult &result);
    void matchLost();

private:
    QTextDocument *m_doc;
    MatchResult m_lastMatch;

    static const QHash<QChar, QChar> s_pairs;
    static const QSet<QChar> s_quotes;
};