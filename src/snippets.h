#pragma once

#include <QObject>
#include <QTextCursor>
#include <QMap>
#include <QRegularExpression>
#include <QSettings>

struct Snippet {
    QString trigger;
    QString content;
    QString description;
    QString language; // empty = all languages
};

class SnippetManager : public QObject
{
    Q_OBJECT
public:
    explicit SnippetManager(QObject *parent = nullptr);

    void loadSnippets();
    void saveSnippets();
    void addSnippet(const Snippet &snippet);
    void removeSnippet(const QString &trigger, const QString &language);
    QList<Snippet> snippetsForLanguage(const QString &language) const;
    QList<Snippet> allSnippets() const;

    // Expand snippet at cursor position
    bool expandSnippet(QTextCursor &cursor, const QString &trigger, const QString &language);

    // Get completion suggestions
    QStringList completionsForPrefix(const QString &prefix, const QString &language) const;

signals:
    void snippetsChanged();

private:
    QMap<QString, QList<Snippet>> m_snippets; // language -> snippets
    QString snippetsDir() const;
    void loadBuiltinSnippets();
    void loadUserSnippets();
    void migrateOldFormat();
};

class SnippetHighlighter : public QObject
{
    Q_OBJECT
public:
    explicit SnippetHighlighter(QTextDocument *doc);

    void setActive(bool active) { m_active = active; }
    bool isActive() const { return m_active; }

    // Handle tab key for placeholder navigation
    bool handleTab(QTextCursor &cursor);
    void cancel();

private:
    QTextDocument *m_doc;
    bool m_active = false;
    int m_currentPlaceholder = 0;
    QList<QTextCursor> m_placeholders;
};