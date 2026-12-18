#include "snippets.h"

#include "translator.h"
#include "highlighter.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTextCursor>

SnippetManager::SnippetManager(QObject *parent)
    : QObject(parent)
{
    loadSnippets();
}

QString SnippetManager::snippetsDir() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/snippets");
}

void SnippetManager::loadSnippets()
{
    m_snippets.clear();
    loadBuiltinSnippets();
    loadUserSnippets();
    migrateOldFormat();
}

void SnippetManager::saveSnippets()
{
    QDir dir(snippetsDir());
    if (!dir.exists())
        dir.mkpath(QStringLiteral("."));

    for (auto it = m_snippets.constBegin(); it != m_snippets.constEnd(); ++it) {
        QString lang = it.key();
        QString filePath = QDir(snippetsDir()).filePath(lang + QStringLiteral(".json"));

        QJsonArray arr;
        for (const Snippet &snip : it.value()) {
            QJsonObject obj;
            obj["trigger"] = snip.trigger;
            obj["content"] = snip.content;
            obj["description"] = snip.description;
            obj["language"] = snip.language;
            arr.append(obj);
        }

        QJsonDocument doc(arr);
        QFile file(filePath);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(doc.toJson(QJsonDocument::Indented));
            file.close();
        }
    }
}

void SnippetManager::addSnippet(const Snippet &snippet)
{
    QString lang = snippet.language.isEmpty() ? QStringLiteral("global") : snippet.language;
    QList<Snippet> &list = m_snippets[lang];

    // Remove existing with same trigger
    list.erase(std::remove_if(list.begin(), list.end(),
                              [&snippet](const Snippet &s) { return s.trigger == snippet.trigger; }),
               list.end());

    list.append(snippet);
    saveSnippets();
    emit snippetsChanged();
}

void SnippetManager::removeSnippet(const QString &trigger, const QString &language)
{
    QString lang = language.isEmpty() ? QStringLiteral("global") : language;
    if (!m_snippets.contains(lang))
        return;

    QList<Snippet> &list = m_snippets[lang];
    list.erase(std::remove_if(list.begin(), list.end(),
                              [&trigger](const Snippet &s) { return s.trigger == trigger; }),
               list.end());

    if (list.isEmpty())
        m_snippets.remove(lang);

    saveSnippets();
    emit snippetsChanged();
}

QList<Snippet> SnippetManager::snippetsForLanguage(const QString &language) const
{
    QList<Snippet> result;
    // Global snippets
    if (m_snippets.contains(QStringLiteral("global")))
        result.append(m_snippets.value(QStringLiteral("global")));

    // Language-specific
    if (!language.isEmpty() && m_snippets.contains(language))
        result.append(m_snippets.value(language));

    return result;
}

QList<Snippet> SnippetManager::allSnippets() const
{
    QList<Snippet> result;
    for (const QList<Snippet> &list : m_snippets) {
        result.append(list);
    }
    return result;
}

bool SnippetManager::expandSnippet(QTextCursor &cursor, const QString &trigger, const QString &language)
{
    QList<Snippet> candidates = snippetsForLanguage(language);
    for (const Snippet &snip : candidates) {
        if (snip.trigger == trigger) {
            QString content = snip.content;
            // Process placeholders: ${N:default} and $N
            // Replace with default text, track positions for tab navigation
            QRegularExpression re(QStringLiteral("\\$\\{(\\d+):([^}]*)\\}|\\$(\\d+)"));
            QString result;
            int lastEnd = 0;
            QList<QPair<int, int>> placeholders; // (position, length)
            auto it = re.globalMatch(content);
            while (it.hasNext()) {
                auto m = it.next();
                int start = m.capturedStart();
                int end = m.capturedEnd();
                result += content.mid(lastEnd, start - lastEnd);
                QString placeholderText;
                int placeholderNum = -1;
                if (m.captured(1).size() > 0) {
                    placeholderNum = m.captured(1).toInt();
                    placeholderText = m.captured(2);
                } else if (m.captured(3).size() > 0) {
                    placeholderNum = m.captured(3).toInt();
                    placeholderText = QString();
                }
                int insertPos = result.size();
                result += placeholderText;
                if (placeholderNum >= 0) {
                    placeholders.append({insertPos, placeholderText.size()});
                }
                lastEnd = end;
            }
            result += content.mid(lastEnd);

            cursor.beginEditBlock();
            cursor.insertText(result);
            cursor.endEditBlock();

            // Position cursor at first placeholder or end of inserted text
            if (!placeholders.isEmpty()) {
                int firstPos = placeholders.first().first;
                int absPos = cursor.position() - (result.size() - firstPos);
                cursor.setPosition(absPos);
            }
            return true;
        }
    }
    return false;
}

QStringList SnippetManager::completionsForPrefix(const QString &prefix, const QString &language) const
{
    QStringList result;
    QList<Snippet> candidates = snippetsForLanguage(language);
    for (const Snippet &snip : candidates) {
        if (snip.trigger.startsWith(prefix, Qt::CaseInsensitive)) {
            result.append(snip.trigger + QStringLiteral("\t") + snip.description);
        }
    }
    return result;
}

void SnippetManager::loadBuiltinSnippets()
{
    // C/C++
    m_snippets[QStringLiteral("cpp")] = {
        {"for", "for (int ${1:i} = 0; ${1:i} < ${2:n}; ++${1:i}) {\n\t${0}\n}", "For loop", "cpp"},
        {"while", "while (${1:condition}) {\n\t${0}\n}", "While loop", "cpp"},
        {"if", "if (${1:condition}) {\n\t${0}\n}", "If statement", "cpp"},
        {"ife", "if (${1:condition}) {\n\t${0}\n} else {\n\t${2}\n}", "If-else", "cpp"},
        {"switch", "switch (${1:expr}) {\n\tcase ${2:value}:\n\t\t${0}\n\t\tbreak;\n\tdefault:\n\t\tbreak;\n}", "Switch", "cpp"},
        {"class", "class ${1:ClassName} {\npublic:\n\t${1:ClassName}() = default;\n\t~${1:ClassName}() = default;\n\nprivate:\n\t${0}\n};", "Class", "cpp"},
        {"func", "${1:void} ${2:functionName}(${3}) {\n\t${0}\n}", "Function", "cpp"},
        {"main", "int main(int argc, char *argv[]) {\n\t${0}\n\treturn 0;\n}", "Main function", "cpp"},
        {"inc", "#include <${1:header}>", "Include", "cpp"},
        {"ns", "namespace ${1:name} {\n\t${0}\n}", "Namespace", "cpp"},
    };

    // Python
    m_snippets[QStringLiteral("python")] = {
        {"def", "def ${1:function_name}(${2}):\n\t${0}", "Function", "python"},
        {"class", "class ${1:ClassName}:\n\tdef __init__(self${2}):\n\t\t${0}", "Class", "python"},
        {"if", "if ${1:condition}:\n\t${0}", "If", "python"},
        {"ife", "if ${1:condition}:\n\t${0}\nelse:\n\t${2}", "If-else", "python"},
        {"for", "for ${1:i} in ${2:range}:\n\t${0}", "For loop", "python"},
        {"while", "while ${1:condition}:\n\t${0}", "While", "python"},
        {"try", "try:\n\t${0}\nexcept ${1:Exception}:\n\t${2}", "Try-except", "python"},
        {"with", "with ${1:expr} as ${2:var}:\n\t${0}", "With", "python"},
        {"main", "if __name__ == \"__main__\":\n\t${0}", "Main block", "python"},
    };

    // JavaScript/TypeScript
    m_snippets[QStringLiteral("javascript")] = {
        {"fn", "function ${1:name}(${2}) {\n\t${0}\n}", "Function", "javascript"},
        {"afn", "const ${1:name} = (${2}) => {\n\t${0}\n};", "Arrow function", "javascript"},
        {"class", "class ${1:ClassName} {\n\tconstructor(${2}) {\n\t\t${0}\n\t}\n}", "Class", "javascript"},
        {"if", "if (${1:condition}) {\n\t${0}\n}", "If", "javascript"},
        {"ife", "if (${1:condition}) {\n\t${0}\n} else {\n\t${2}\n}", "If-else", "javascript"},
        {"for", "for (let ${1:i} = 0; ${1:i} < ${2:length}; ${1:i}++) {\n\t${0}\n}", "For loop", "javascript"},
        {"foreach", "${1:array}.forEach(${2:item} => {\n\t${0}\n});", "ForEach", "javascript"},
        {"map", "${1:array}.map(${2:item} => ${0})", "Map", "javascript"},
        {"filter", "${1:array}.filter(${2:item} => ${0})", "Filter", "javascript"},
        {"reduce", "${1:array}.reduce((${2:acc}, ${3:item}) => ${0}, ${4:initial})", "Reduce", "javascript"},
        {"promise", "new Promise((resolve, reject) => {\n\t${0}\n})", "Promise", "javascript"},
        {"async", "async function ${1:name}(${2}) {\n\t${0}\n}", "Async function", "javascript"},
        {"import", "import ${1:name} from '${2:module}';", "Import", "javascript"},
        {"export", "export ${1:default} ${2:name};", "Export", "javascript"},
        {"cl", "console.log(${1});", "Console log", "javascript"},
    };
    m_snippets[QStringLiteral("typescript")] = m_snippets[QStringLiteral("javascript")];

    // HTML
    m_snippets[QStringLiteral("html")] = {
        {"html5", "<!DOCTYPE html>\n<html lang=\"${1:en}\">\n<head>\n\t<meta charset=\"UTF-8\">\n\t<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n\t<title>${2:Document}</title>\n</head>\n<body>\n\t${0}\n</body>\n</html>", "HTML5 boilerplate", "html"},
        {"div", "<div class=\"${1:class}\">${0}</div>", "Div", "html"},
        {"span", "<span class=\"${1:class}\">${0}</span>", "Span", "html"},
        {"a", "<a href=\"${1:#}\">${0}</a>", "Link", "html"},
        {"img", "<img src=\"${1:src}\" alt=\"${2:alt}\">", "Image", "html"},
        {"script", "<script src=\"${1:src}\"></script>", "Script", "html"},
        {"link", "<link rel=\"${1:stylesheet}\" href=\"${2:href}\">", "Link CSS", "html"},
    };

    // CSS
    m_snippets[QStringLiteral("css")] = {
        {"rule", "${1:selector} {\n\t${2:property}: ${3:value};\n}", "CSS Rule", "css"},
        {"media", "@media ${1:screen and (max-width: 768px)} {\n\t${0}\n}", "Media query", "css"},
        {"flex", "display: flex;\njustify-content: ${1:center};\nalign-items: ${2:center};", "Flexbox", "css"},
        {"grid", "display: grid;\ngrid-template-columns: ${1:repeat(3, 1fr)};\ngap: ${2:1rem};", "Grid", "css"},
    };

    // JSON
    m_snippets[QStringLiteral("json")] = {
        {"obj", "{\n\t\"${1:key}\": \"${2:value}\"\n}", "Object", "json"},
        {"arr", "[\n\t${1:value}\n]", "Array", "json"},
    };

    // Shell
    m_snippets[QStringLiteral("shell")] = {
        {"#!/bin/bash", "#!/bin/bash\n\n${0}", "Bash shebang", "shell"},
        {"if", "if [ ${1:condition} ]; then\n\t${0}\nfi", "If", "shell"},
        {"for", "for ${1:i} in ${2:items}; do\n\t${0}\ndone", "For loop", "shell"},
        {"func", "${1:name}() {\n\t${0}\n}", "Function", "shell"},
    };

    // Global snippets
    m_snippets[QStringLiteral("global")] = {
        {"todo", "// TODO: ${0}", "TODO comment", ""},
        {"fixme", "// FIXME: ${0}", "FIXME comment", ""},
        {"note", "// NOTE: ${0}", "NOTE comment", ""},
        {"license", "/**\n * ${1:Project} - ${2:Description}\n * Copyright (C) ${3:Year} ${4:Author}\n */", "License header", ""},
    };
}

void SnippetManager::loadUserSnippets()
{
    QDir dir(snippetsDir());
    if (!dir.exists())
        return;

    QStringList files = dir.entryList(QStringList() << QStringLiteral("*.json"), QDir::Files);
    for (const QString &file : files) {
        QString lang = file;
        lang.chop(5); // Remove .json

        QFile f(dir.filePath(file));
        if (!f.open(QIODevice::ReadOnly))
            continue;

        QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        f.close();

        if (doc.isNull() || !doc.isArray())
            continue;

        QJsonArray arr = doc.array();
        QList<Snippet> list;
        for (const QJsonValue &val : arr) {
            QJsonObject obj = val.toObject();
            Snippet s;
            s.trigger = obj["trigger"].toString();
            s.content = obj["content"].toString();
            s.description = obj["description"].toString();
            s.language = obj["language"].toString();
            if (s.language.isEmpty())
                s.language = lang;
            list.append(s);
        }

        if (!list.isEmpty()) {
            // Merge with existing
            QList<Snippet> &existing = m_snippets[lang];
            for (const Snippet &s : list) {
                // Remove duplicates
                existing.erase(std::remove_if(existing.begin(), existing.end(),
                                              [&s](const Snippet &e) { return e.trigger == s.trigger; }),
                               existing.end());
                existing.append(s);
            }
        }
    }
}

void SnippetManager::migrateOldFormat()
{
    // Could migrate from old config format if needed
}

// ============================================================================

SnippetHighlighter::SnippetHighlighter(QTextDocument *doc)
    : QObject(doc)
    , m_doc(doc)
{
}

bool SnippetHighlighter::handleTab(QTextCursor &cursor)
{
    if (!m_active)
        return false;

    if (m_currentPlaceholder < m_placeholders.size()) {
        QTextCursor ph = m_placeholders[m_currentPlaceholder];
        ph.setPosition(ph.anchor(), QTextCursor::KeepAnchor);
        cursor = ph;
        ++m_currentPlaceholder;
        return true;
    } else {
        // Exit snippet mode
        m_active = false;
        m_placeholders.clear();
        m_currentPlaceholder = 0;
        return false;
    }
}

void SnippetHighlighter::cancel()
{
    m_active = false;
    m_placeholders.clear();
    m_currentPlaceholder = 0;
}