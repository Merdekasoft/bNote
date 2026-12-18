#include "bracketmatcher.h"

#include <QTextBlock>

const QHash<QChar, QChar> BracketMatcher::s_pairs = {
    {QLatin1Char('('), QLatin1Char(')')},
    {QLatin1Char('['), QLatin1Char(']')},
    {QLatin1Char('{'), QLatin1Char('}')},
    {QLatin1Char('<'), QLatin1Char('>')},
};

const QSet<QChar> BracketMatcher::s_quotes = {
    QLatin1Char('"'),
    QLatin1Char('\''),
    QLatin1Char('`'),
};

BracketMatcher::BracketMatcher(QTextDocument *doc, QObject *parent)
    : QObject(parent)
    , m_doc(doc)
{
}

bool BracketMatcher::isOpeningBracket(QChar c)
{
    return s_pairs.contains(c);
}

bool BracketMatcher::isClosingBracket(QChar c)
{
    return s_pairs.values().contains(c);
}

bool BracketMatcher::isQuote(QChar c)
{
    return s_quotes.contains(c);
}

QChar BracketMatcher::closingChar(QChar open)
{
    return s_pairs.value(open, QChar());
}

BracketMatcher::MatchResult BracketMatcher::matchAt(const QTextCursor &cursor) const
{
    return matchAt(cursor.position());
}

BracketMatcher::MatchResult BracketMatcher::matchAt(int position) const
{
    MatchResult result;
    if (!m_doc || position < 0 || position > m_doc->characterCount())
        return result;

    const QString text = m_doc->toPlainText();
    if (position >= text.length())
        return result;

    QChar c = text.at(position);

    // Check if cursor is on an opening bracket
    if (isOpeningBracket(c)) {
        QChar close = s_pairs.value(c);
        int depth = 1;
        for (int i = position + 1; i < text.length(); ++i) {
            QChar ch = text.at(i);
            if (ch == c)
                ++depth;
            else if (ch == close)
                --depth;
            if (depth == 0) {
                result.matched = true;
                result.openChar = c;
                result.closeChar = close;
                result.openCursor = QTextCursor(m_doc);
                result.openCursor.setPosition(position);
                result.openCursor.setPosition(position + 1, QTextCursor::KeepAnchor);
                result.closeCursor = QTextCursor(m_doc);
                result.closeCursor.setPosition(i);
                result.closeCursor.setPosition(i + 1, QTextCursor::KeepAnchor);
                return result;
            }
        }
    }
    // Check if cursor is on a closing bracket
    else if (isClosingBracket(c)) {
        QChar open = s_pairs.key(c);
        int depth = 1;
        for (int i = position - 1; i >= 0; --i) {
            QChar ch = text.at(i);
            if (ch == c)
                ++depth;
            else if (ch == open)
                --depth;
            if (depth == 0) {
                result.matched = true;
                result.openChar = open;
                result.closeChar = c;
                result.openCursor = QTextCursor(m_doc);
                result.openCursor.setPosition(i);
                result.openCursor.setPosition(i + 1, QTextCursor::KeepAnchor);
                result.closeCursor = QTextCursor(m_doc);
                result.closeCursor.setPosition(position);
                result.closeCursor.setPosition(position + 1, QTextCursor::KeepAnchor);
                return result;
            }
        }
    }
    // Check if cursor is next to a bracket (after opening or before closing)
    else if (position > 0) {
        QChar prev = text.at(position - 1);
        if (isOpeningBracket(prev)) {
            return matchAt(position - 1);
        } else if (isClosingBracket(prev)) {
            return matchAt(position - 1);
        }
    }
    if (position < text.length()) {
        QChar next = text.at(position);
        if (isOpeningBracket(next)) {
            return matchAt(position);
        } else if (isClosingBracket(next)) {
            return matchAt(position);
        }
    }

    return result;
}