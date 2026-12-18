#include "highlighter.h"
#include "thememanager.h"
#include "theme.h"

#include "translator.h"

#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>

struct SyntaxDef {
    QSet<QString> keywords;
    QSet<QString> types;
    QStringList lineComments;
    QString blockStart;
    QString blockEnd;
    QString quotes;             // single-line string delimiters
    QStringList multiDelims;    // multi-line string delimiters (block states 2, 3, ...)
    bool caseInsensitive = false;
    bool functions = false;     // identifier followed by '(' is a function
    bool capitalTypes = false;  // CamelCase identifiers are types
    bool decorators = false;    // @name
    bool dollarVars = false;    // shell $VAR
    bool preprocessor = false;  // C #include / #define
    bool css = false;
    bool jsonKeys = false;
    bool dashIdent = false;
};

namespace {

QSet<QString> words(const char *s)
{
    const QStringList l = QString::fromLatin1(s).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return QSet<QString>(l.begin(), l.end());
}

const QList<SyntaxDef> &defs()
{
    static const QList<SyntaxDef> all = [] {
        QList<SyntaxDef> d(int(Syntax::Count));

        {   // C / C++
            SyntaxDef &x = d[int(Syntax::Cpp)];
            x.keywords = words(
                "alignas alignof and auto bool break case catch char class const consteval constexpr "
                "const_cast continue decltype default delete do double dynamic_cast else enum explicit "
                "export extern false final float for friend goto if inline int long mutable namespace new "
                "noexcept not nullptr operator or override private protected public register "
                "reinterpret_cast return short signed sizeof static static_assert static_cast struct "
                "switch template this thread_local throw true try typedef typeid typename union unsigned "
                "using virtual void volatile while signals slots emit foreach Q_OBJECT Q_SIGNALS Q_SLOTS");
            x.types = words("size_t ssize_t ptrdiff_t int8_t int16_t int32_t int64_t uint8_t uint16_t "
                            "uint32_t uint64_t intptr_t uintptr_t wchar_t char16_t char32_t FILE string vector "
                            "map set unique_ptr shared_ptr");
            x.lineComments = {"//"};
            x.blockStart = "/*";
            x.blockEnd = "*/";
            x.quotes = "\"'";
            x.functions = x.capitalTypes = x.preprocessor = true;
        }
        {   // Java / Kotlin / C#
            SyntaxDef &x = d[int(Syntax::Java)];
            x.keywords = words(
                "abstract assert as boolean break by byte case catch char class companion const continue "
                "data default do double else enum extends false final finally float for fun goto if "
                "implements import in inline instanceof int interface internal is lateinit long native "
                "namespace new null object open override package private protected public readonly return "
                "sealed short static strictfp super suspend switch synchronized this throw throws "
                "transient true try typealias using val var void volatile when while");
            x.lineComments = {"//"};
            x.blockStart = "/*";
            x.blockEnd = "*/";
            x.quotes = "\"'";
            x.multiDelims = {"\"\"\""};
            x.functions = x.capitalTypes = x.decorators = true;
        }
        {   // Python
            SyntaxDef &x = d[int(Syntax::Python)];
            x.keywords = words(
                "and as assert async await break case class continue def del elif else except False "
                "finally for from global if import in is lambda match None nonlocal not or pass raise "
                "return True try while with yield self cls");
            x.types = words("int str float bool list dict set tuple bytes object type range print len");
            x.lineComments = {"#"};
            x.quotes = "\"'";
            x.multiDelims = {"\"\"\"", "'''"};
            x.functions = x.capitalTypes = x.decorators = true;
        }
        {   // JavaScript / TypeScript
            SyntaxDef &x = d[int(Syntax::JavaScript)];
            x.keywords = words(
                "abstract as async await break case catch class const continue debugger declare default "
                "delete do else enum export extends false finally for from function get if implements "
                "import in instanceof interface let namespace new null of private protected public "
                "readonly return set static super switch this throw true try type typeof undefined var "
                "void while with yield");
            x.types = words("string number boolean any unknown never object Promise Array Map Set console "
                            "document window");
            x.lineComments = {"//"};
            x.blockStart = "/*";
            x.blockEnd = "*/";
            x.quotes = "\"'";
            x.multiDelims = {"`"};
            x.functions = x.capitalTypes = x.decorators = true;
        }
        {   // JSON
            SyntaxDef &x = d[int(Syntax::Json)];
            x.keywords = words("true false null");
            x.lineComments = {"//"};
            x.blockStart = "/*";
            x.blockEnd = "*/";
            x.quotes = "\"";
            x.jsonKeys = true;
        }
        {   // CSS
            SyntaxDef &x = d[int(Syntax::Css)];
            x.keywords = words("important inherit initial unset none auto");
            x.blockStart = "/*";
            x.blockEnd = "*/";
            x.lineComments = {"//"};
            x.quotes = "\"'";
            x.css = x.dashIdent = true;
        }
        {   // Shell
            SyntaxDef &x = d[int(Syntax::Shell)];
            x.keywords = words(
                "if then else elif fi for while until do done case esac in function select return exit "
                "break continue local export readonly declare unset source alias time");
            x.types = words("echo printf read cd pwd test set shift eval exec trap kill wait sudo cat grep "
                            "sed awk ls mkdir rm cp mv chmod chown apt git make");
            x.lineComments = {"#"};
            x.quotes = "\"'`";
            x.dollarVars = true;
            x.dashIdent = true;
        }
        {   // SQL
            SyntaxDef &x = d[int(Syntax::Sql)];
            x.keywords = words(
                "select from where insert into values update set delete create table alter drop index "
                "view join inner left right outer full cross on as and or not null is in like between "
                "exists group by order having limit offset union all distinct case when then else end "
                "primary key foreign references default unique check constraint begin commit rollback "
                "transaction database schema grant revoke asc desc true false add column if");
            x.types = words("int integer bigint smallint tinyint varchar char text date datetime timestamp "
                            "boolean decimal numeric float double real blob serial");
            x.caseInsensitive = true;
            x.lineComments = {"--"};
            x.blockStart = "/*";
            x.blockEnd = "*/";
            x.quotes = "'\"`";
            x.functions = true;
        }
        {   // Config / INI / YAML (value part)
            SyntaxDef &x = d[int(Syntax::Config)];
            x.keywords = words("true false yes no on off null none True False");
            x.lineComments = {"#"};
            x.quotes = "\"'";
        }
        return d;
    }();
    return all;
}

int findClose(const QString &text, int from, const QString &delim)
{
    for (int j = from; j + delim.size() <= text.size();) {
        if (text.at(j) == QLatin1Char('\\')) {
            j += 2;
            continue;
        }
        if (text.mid(j, delim.size()) == delim)
            return j;
        ++j;
    }
    return -1;
}

bool isIdentChar(QChar c, bool dash)
{
    return c.isLetterOrNumber() || c == QLatin1Char('_') || (dash && c == QLatin1Char('-'));
}

} // namespace

// ---------------------------------------------------------------------------

QString syntaxName(Syntax s)
{
    switch (s) {
    case Syntax::Plain: return TR("Plain Text");
    case Syntax::Cpp: return QStringLiteral("C / C++");
    case Syntax::Java: return QStringLiteral("Java / Kotlin / C#");
    case Syntax::Python: return QStringLiteral("Python");
    case Syntax::JavaScript: return QStringLiteral("JavaScript / TypeScript");
    case Syntax::Json: return QStringLiteral("JSON");
    case Syntax::Html: return QStringLiteral("HTML / XML");
    case Syntax::Css: return QStringLiteral("CSS");
    case Syntax::Shell: return QStringLiteral("Shell");
    case Syntax::Sql: return QStringLiteral("SQL");
    case Syntax::Markdown: return QStringLiteral("Markdown");
    case Syntax::Config: return TR("Config / INI / YAML");
    case Syntax::Count: break;
    }
    return {};
}

Syntax syntaxFromFileName(const QString &fileName)
{
    const QFileInfo fi(fileName);
    const QString ext = fi.suffix().toLower();
    const QString base = fi.fileName().toLower();

    static const QHash<QString, Syntax> byExt = {
        {"c", Syntax::Cpp}, {"h", Syntax::Cpp}, {"cc", Syntax::Cpp}, {"cpp", Syntax::Cpp},
        {"cxx", Syntax::Cpp}, {"hpp", Syntax::Cpp}, {"hh", Syntax::Cpp}, {"hxx", Syntax::Cpp},
        {"java", Syntax::Java}, {"kt", Syntax::Java}, {"kts", Syntax::Java}, {"cs", Syntax::Java},
        {"py", Syntax::Python}, {"pyw", Syntax::Python},
        {"js", Syntax::JavaScript}, {"mjs", Syntax::JavaScript}, {"cjs", Syntax::JavaScript},
        {"jsx", Syntax::JavaScript}, {"ts", Syntax::JavaScript}, {"tsx", Syntax::JavaScript},
        {"json", Syntax::Json}, {"jsonc", Syntax::Json},
        {"html", Syntax::Html}, {"htm", Syntax::Html}, {"xml", Syntax::Html}, {"svg", Syntax::Html},
        {"xhtml", Syntax::Html}, {"xsl", Syntax::Html}, {"ui", Syntax::Html}, {"qrc", Syntax::Html},
        {"css", Syntax::Css}, {"scss", Syntax::Css}, {"less", Syntax::Css},
        {"sh", Syntax::Shell}, {"bash", Syntax::Shell}, {"zsh", Syntax::Shell}, {"ksh", Syntax::Shell},
        {"sql", Syntax::Sql},
        {"md", Syntax::Markdown}, {"markdown", Syntax::Markdown},
        {"ini", Syntax::Config}, {"conf", Syntax::Config}, {"cfg", Syntax::Config},
        {"desktop", Syntax::Config}, {"yaml", Syntax::Config}, {"yml", Syntax::Config},
        {"toml", Syntax::Config}, {"service", Syntax::Config}, {"properties", Syntax::Config},
        {"env", Syntax::Config},
    };
    if (base == ".bashrc" || base == ".profile" || base == ".zshrc" || base == ".bash_profile")
        return Syntax::Shell;
    return byExt.value(ext, Syntax::Plain);
}

Syntax syntaxFromFirstLine(const QString &line)
{
    if (!line.startsWith(QLatin1String("#!")))
        return Syntax::Plain;
    if (line.contains(QLatin1String("python")))
        return Syntax::Python;
    if (line.contains(QLatin1String("node")))
        return Syntax::JavaScript;
    if (line.contains(QLatin1String("sh")))
        return Syntax::Shell;
    return Syntax::Plain;
}

// ---------------------------------------------------------------------------

SyntaxHighlighter::SyntaxHighlighter(QTextDocument *doc)
    : QSyntaxHighlighter(doc)
{
    setTheme(themeManager().theme());
}

void SyntaxHighlighter::setTheme(const Theme &t)
{
    auto make = [](const QColor &c, bool italic = false, bool bold = false) {
        QTextCharFormat f;
        f.setForeground(c);
        f.setFontItalic(italic);
        if (bold)
            f.setFontWeight(QFont::DemiBold);
        return f;
    };
    m_fmt[Keyword] = make(t.synKeyword);
    m_fmt[Type] = make(t.synType);
    m_fmt[String] = make(t.synString);
    m_fmt[Comment] = make(t.synComment, true);
    m_fmt[Number] = make(t.synNumber);
    m_fmt[Function] = make(t.synFunction);
    m_fmt[Special] = make(t.synStringSpecial);
    m_fmt[Heading] = make(t.synFunction, false, true);
    if (m_syntax != Syntax::Plain)
        rehighlight();
}

void SyntaxHighlighter::setSyntax(Syntax s)
{
    if (m_syntax == s)
        return;
    m_syntax = s;
    rehighlight();
}

void SyntaxHighlighter::highlightBlock(const QString &text)
{
    setCurrentBlockState(0);
    switch (m_syntax) {
    case Syntax::Plain:
    case Syntax::Count:
        return;
    case Syntax::Html: highlightHtml(text); return;
    case Syntax::Markdown: highlightMarkdown(text); return;
    case Syntax::Config: highlightConfig(text); return;
    default: highlightGeneric(text, defs().at(int(m_syntax)), 0); return;
    }
}

void SyntaxHighlighter::highlightGeneric(const QString &text, const SyntaxDef &d, int from)
{
    const int n = text.size();
    int i = from;

    // Continue a construct that started on an earlier line.
    const int prev = (from == 0) ? previousBlockState() : 0;
    if (prev == 1 && !d.blockEnd.isEmpty()) {
        const int end = text.indexOf(d.blockEnd, i);
        if (end < 0) {
            setFormat(0, n, m_fmt[Comment]);
            setCurrentBlockState(1);
            return;
        }
        i = end + d.blockEnd.size();
        setFormat(0, i, m_fmt[Comment]);
    } else if (prev >= 2 && prev - 2 < d.multiDelims.size()) {
        const QString &delim = d.multiDelims.at(prev - 2);
        const int end = findClose(text, i, delim);
        if (end < 0) {
            setFormat(0, n, m_fmt[String]);
            setCurrentBlockState(prev);
            return;
        }
        i = end + delim.size();
        setFormat(0, i, m_fmt[String]);
    }

    while (i < n) {
        const QChar c = text.at(i);
        if (c.isSpace()) {
            ++i;
            continue;
        }

        // Block comment
        if (!d.blockStart.isEmpty() && text.mid(i, d.blockStart.size()) == d.blockStart) {
            const int end = text.indexOf(d.blockEnd, i + d.blockStart.size());
            if (end < 0) {
                setFormat(i, n - i, m_fmt[Comment]);
                setCurrentBlockState(1);
                return;
            }
            const int stop = end + d.blockEnd.size();
            setFormat(i, stop - i, m_fmt[Comment]);
            i = stop;
            continue;
        }

        // Line comment
        bool isComment = false;
        for (const QString &lc : d.lineComments) {
            if (text.mid(i, lc.size()) == lc) {
                isComment = true;
                break;
            }
        }
        if (isComment) {
            setFormat(i, n - i, m_fmt[Comment]);
            return;
        }

        // Multi-line string delimiters (Python docstrings, JS template literals, ...)
        bool handled = false;
        for (int k = 0; k < d.multiDelims.size(); ++k) {
            const QString &delim = d.multiDelims.at(k);
            if (text.mid(i, delim.size()) != delim)
                continue;
            const int end = findClose(text, i + delim.size(), delim);
            if (end < 0) {
                setFormat(i, n - i, m_fmt[String]);
                setCurrentBlockState(2 + k);
                return;
            }
            const int stop = end + delim.size();
            setFormat(i, stop - i, m_fmt[String]);
            i = stop;
            handled = true;
            break;
        }
        if (handled)
            continue;

        // Single-line strings
        if (d.quotes.contains(c)) {
            int j = i + 1;
            while (j < n) {
                if (text.at(j) == QLatin1Char('\\')) {
                    j += 2;
                    continue;
                }
                if (text.at(j) == c)
                    break;
                ++j;
            }
            const int stop = (j < n) ? j + 1 : n;
            bool isKey = false;
            if (d.jsonKeys) {
                int k = stop;
                while (k < n && text.at(k).isSpace())
                    ++k;
                isKey = (k < n && text.at(k) == QLatin1Char(':'));
            }
            setFormat(i, stop - i, m_fmt[isKey ? Type : String]);
            i = stop;
            continue;
        }

        // Preprocessor (C/C++): #include <x>, #define ...
        if (d.preprocessor && c == QLatin1Char('#') && text.left(i).trimmed().isEmpty()) {
            int j = i + 1;
            while (j < n && text.at(j).isSpace())
                ++j;
            const int ws = j;
            while (j < n && text.at(j).isLetter())
                ++j;
            setFormat(i, j - i, m_fmt[Special]);
            const QString word = text.mid(ws, j - ws);
            if (word == QLatin1String("include") || word == QLatin1String("import")) {
                while (j < n && text.at(j).isSpace())
                    ++j;
                if (j < n && text.at(j) == QLatin1Char('<')) {
                    const int end = text.indexOf(QLatin1Char('>'), j);
                    const int stop = (end < 0) ? n : end + 1;
                    setFormat(j, stop - j, m_fmt[String]);
                    j = stop;
                }
            }
            i = j;
            continue;
        }

        // Decorators / annotations
        if (d.decorators && c == QLatin1Char('@') && i + 1 < n && text.at(i + 1).isLetter()) {
            int j = i + 1;
            while (j < n && (text.at(j).isLetterOrNumber() || text.at(j) == QLatin1Char('_') || text.at(j) == QLatin1Char('.')))
                ++j;
            setFormat(i, j - i, m_fmt[Special]);
            i = j;
            continue;
        }

        // Shell variables
        if (d.dollarVars && c == QLatin1Char('$')) {
            int j = i + 1;
            if (j < n && text.at(j) == QLatin1Char('{')) {
                const int end = text.indexOf(QLatin1Char('}'), j);
                j = (end < 0) ? n : end + 1;
            } else if (j < n && (text.at(j).isLetter() || text.at(j) == QLatin1Char('_'))) {
                while (j < n && (text.at(j).isLetterOrNumber() || text.at(j) == QLatin1Char('_')))
                    ++j;
            } else if (j < n) {
                ++j; // $1 $? $# $@ ...
            }
            setFormat(i, j - i, m_fmt[Special]);
            i = j;
            continue;
        }

        // CSS at-rules, ids and classes
        if (d.css) {
            if (c == QLatin1Char('@') && i + 1 < n && text.at(i + 1).isLetter()) {
                int j = i + 1;
                while (j < n && isIdentChar(text.at(j), true))
                    ++j;
                setFormat(i, j - i, m_fmt[Keyword]);
                i = j;
                continue;
            }
            const bool idStart = (c == QLatin1Char('#') && i + 1 < n && isIdentChar(text.at(i + 1), true));
            const bool classStart = (c == QLatin1Char('.') && i + 1 < n && text.at(i + 1).isLetter());
            if (idStart || classStart) {
                int j = i + 1;
                while (j < n && isIdentChar(text.at(j), true))
                    ++j;
                setFormat(i, j - i, m_fmt[Type]);
                i = j;
                continue;
            }
        }

        // Numbers
        if (c.isDigit() || (c == QLatin1Char('.') && i + 1 < n && text.at(i + 1).isDigit())) {
            int j = i + 1;
            while (j < n && (text.at(j).isLetterOrNumber() || text.at(j) == QLatin1Char('.') || text.at(j) == QLatin1Char('_')))
                ++j;
            setFormat(i, j - i, m_fmt[Number]);
            i = j;
            continue;
        }

        // Identifiers, keywords
        const bool dollarIdent = (c == QLatin1Char('$') && !d.dollarVars);
        if (c.isLetter() || c == QLatin1Char('_') || dollarIdent) {
            int j = i + 1;
            while (j < n && (isIdentChar(text.at(j), d.dashIdent) || (!d.dollarVars && text.at(j) == QLatin1Char('$'))))
                ++j;
            const QString word = text.mid(i, j - i);
            const QString key = d.caseInsensitive ? word.toLower() : word;

            int k = j;
            while (k < n && text.at(k) == QLatin1Char(' '))
                ++k;
            const bool callNext = (k < n && text.at(k) == QLatin1Char('('));

            if (d.keywords.contains(key)) {
                setFormat(i, j - i, m_fmt[Keyword]);
            } else if (d.types.contains(key)) {
                setFormat(i, j - i, m_fmt[Type]);
            } else if (d.css) {
                // property name: "color: red;" (but not selectors like "a:hover {")
                const bool propColon = (k < n && text.at(k) == QLatin1Char(':') && !(k + 1 < n && text.at(k + 1) == QLatin1Char(':')));
                if (propColon && text.indexOf(QLatin1Char('{'), j) < 0)
                    setFormat(i, j - i, m_fmt[Function]);
            } else if (d.capitalTypes && word.size() > 1 && word.at(0).isUpper() && word != word.toUpper()) {
                setFormat(i, j - i, m_fmt[Type]);
            } else if (d.functions && callNext) {
                setFormat(i, j - i, m_fmt[Function]);
            }
            i = j;
            continue;
        }

        ++i;
    }
}

void SyntaxHighlighter::highlightHtml(const QString &text)
{
    const int n = text.size();
    int i = 0;

    if (previousBlockState() == 1) {
        const int end = text.indexOf(QLatin1String("-->"));
        if (end < 0) {
            setFormat(0, n, m_fmt[Comment]);
            setCurrentBlockState(1);
            return;
        }
        i = end + 3;
        setFormat(0, i, m_fmt[Comment]);
    }

    while (i < n) {
        const QChar c = text.at(i);
        if (text.mid(i, 4) == QLatin1String("<!--")) {
            const int end = text.indexOf(QLatin1String("-->"), i + 4);
            if (end < 0) {
                setFormat(i, n - i, m_fmt[Comment]);
                setCurrentBlockState(1);
                return;
            }
            setFormat(i, end + 3 - i, m_fmt[Comment]);
            i = end + 3;
        } else if (c == QLatin1Char('<')) {
            int j = i + 1;
            if (j < n && (text.at(j) == QLatin1Char('/') || text.at(j) == QLatin1Char('?') || text.at(j) == QLatin1Char('!')))
                ++j;
            while (j < n && (text.at(j).isLetterOrNumber() || text.at(j) == QLatin1Char('-') || text.at(j) == QLatin1Char(':') || text.at(j) == QLatin1Char('_')))
                ++j;
            setFormat(i, j - i, m_fmt[Keyword]);
            // attributes
            while (j < n && text.at(j) != QLatin1Char('>')) {
                const QChar a = text.at(j);
                if (a == QLatin1Char('"') || a == QLatin1Char('\'')) {
                    const int end = text.indexOf(a, j + 1);
                    const int stop = (end < 0) ? n : end + 1;
                    setFormat(j, stop - j, m_fmt[String]);
                    j = stop;
                } else if (a.isLetter() || a == QLatin1Char('_') || a == QLatin1Char(':')) {
                    int k = j;
                    while (k < n && (text.at(k).isLetterOrNumber() || text.at(k) == QLatin1Char('-') || text.at(k) == QLatin1Char('_') || text.at(k) == QLatin1Char(':') || text.at(k) == QLatin1Char('.')))
                        ++k;
                    setFormat(j, k - j, m_fmt[Type]);
                    j = k;
                } else {
                    ++j;
                }
            }
            if (j < n) {
                const int start = (j > 0 && text.at(j - 1) == QLatin1Char('/')) ? j - 1 : j;
                setFormat(start, j + 1 - start, m_fmt[Keyword]);
                ++j;
            }
            i = j;
        } else if (c == QLatin1Char('&')) {
            const int end = text.indexOf(QLatin1Char(';'), i);
            if (end > i && end - i < 10) {
                setFormat(i, end + 1 - i, m_fmt[Number]);
                i = end + 1;
            } else {
                ++i;
            }
        } else {
            ++i;
        }
    }
}

void SyntaxHighlighter::highlightMarkdown(const QString &text)
{
    const int n = text.size();

    if (previousBlockState() == 2) {
        setFormat(0, n, m_fmt[String]);
        if (text.startsWith(QLatin1String("```")) || text.startsWith(QLatin1String("~~~")))
            setCurrentBlockState(0);
        else
            setCurrentBlockState(2);
        return;
    }
    if (text.startsWith(QLatin1String("```")) || text.startsWith(QLatin1String("~~~"))) {
        setFormat(0, n, m_fmt[String]);
        setCurrentBlockState(2);
        return;
    }

    static const QRegularExpression heading(QStringLiteral("^#{1,6}\\s"));
    static const QRegularExpression rule(QStringLiteral("^\\s*([-*_])(\\s*\\1){2,}\\s*$"));
    static const QRegularExpression list(QStringLiteral("^\\s*([-*+]|\\d+[.)])\\s"));
    static const QRegularExpression code(QStringLiteral("`[^`]+`"));
    static const QRegularExpression bold(QStringLiteral("(\\*\\*|__)(?=\\S).+?(?<=\\S)\\1"));
    static const QRegularExpression link(QStringLiteral("!?\\[[^\\]]*\\]\\([^)]*\\)"));

    if (heading.match(text).hasMatch()) {
        setFormat(0, n, m_fmt[Heading]);
        return;
    }
    if (rule.match(text).hasMatch()) {
        setFormat(0, n, m_fmt[Comment]);
        return;
    }
    if (text.startsWith(QLatin1Char('>'))) {
        setFormat(0, n, m_fmt[Comment]);
        return;
    }
    const auto lm = list.match(text);
    if (lm.hasMatch())
        setFormat(lm.capturedStart(), lm.capturedLength(), m_fmt[Special]);

    for (auto it = link.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(), m.capturedLength(), m_fmt[Type]);
    }
    for (auto it = bold.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(), m.capturedLength(), m_fmt[Heading]);
    }
    for (auto it = code.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(), m.capturedLength(), m_fmt[String]);
    }
}

void SyntaxHighlighter::highlightConfig(const QString &text)
{
    const int n = text.size();
    int i = 0;
    while (i < n && text.at(i).isSpace())
        ++i;
    if (i >= n)
        return;

    if (text.at(i) == QLatin1Char('#') || text.at(i) == QLatin1Char(';')) {
        setFormat(i, n - i, m_fmt[Comment]);
        return;
    }
    if (text.at(i) == QLatin1Char('[')) {
        const int end = text.indexOf(QLatin1Char(']'), i);
        if (end > 0) {
            setFormat(i, end + 1 - i, m_fmt[Keyword]);
            return;
        }
    }

    static const QRegularExpression key(QStringLiteral("^\\s*(?:-\\s+)?([\\w.\\-/\\[\\]@]+)\\s*(=|:(?=\\s|$))"));
    const auto m = key.match(text);
    int valueStart = 0;
    if (m.hasMatch()) {
        setFormat(m.capturedStart(1), m.capturedLength(1), m_fmt[Type]);
        valueStart = m.capturedEnd(2);
    }
    highlightGeneric(text, defs().at(int(Syntax::Config)), valueStart);
}
