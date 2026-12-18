#pragma once

#include "theme.h"

#include <QSyntaxHighlighter>
#include <QTextCharFormat>

enum class Syntax {
    Plain,
    Cpp,
    Java,
    Python,
    JavaScript,
    Json,
    Html,
    Css,
    Shell,
    Sql,
    Markdown,
    Config,
    Count
};

QString syntaxName(Syntax s);
Syntax syntaxFromFileName(const QString &fileName);
Syntax syntaxFromFirstLine(const QString &line);

struct SyntaxDef;

class SyntaxHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit SyntaxHighlighter(QTextDocument *doc);

    void setSyntax(Syntax s);
    Syntax syntax() const { return m_syntax; }
    void setTheme(const Theme &t);

protected:
    void highlightBlock(const QString &text) override;

private:
    enum Fmt { Keyword, Type, String, Comment, Number, Function, Special, Heading, FmtCount };

    void highlightGeneric(const QString &text, const SyntaxDef &d, int from);
    void highlightHtml(const QString &text);
    void highlightMarkdown(const QString &text);
    void highlightConfig(const QString &text);

    Syntax m_syntax = Syntax::Plain;
    QTextCharFormat m_fmt[FmtCount];
};
