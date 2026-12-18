#include "bookmarks.h"

#include "translator.h"
#include "theme.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QPainter>
#include <QSettings>
#include <QStandardPaths>

BookmarkManager::BookmarkManager(QObject *parent)
    : QObject(parent)
{
    loadSettings();
}

void BookmarkManager::addBookmark(const QString &filePath, int line, const QString &preview)
{
    if (filePath.isEmpty() || line < 0)
        return;

    Bookmark bm;
    bm.line = line;
    bm.filePath = filePath;
    bm.previewText = preview.trimmed();
    bm.timestamp = QDateTime::currentDateTime();

    QList<Bookmark> &list = m_bookmarks[filePath];
    // Remove existing bookmark on same line
    list.erase(std::remove_if(list.begin(), list.end(),
                              [line](const Bookmark &b) { return b.line == line; }),
               list.end());
    // Insert sorted by line
    auto it = std::lower_bound(list.begin(), list.end(), line,
                               [](const Bookmark &b, int l) { return b.line < l; });
    list.insert(it, bm);

    saveSettings();
    emit bookmarksChanged(filePath);
    emit bookmarkAdded(bm);
}

void BookmarkManager::removeBookmark(const QString &filePath, int line)
{
    if (!m_bookmarks.contains(filePath))
        return;

    QList<Bookmark> &list = m_bookmarks[filePath];
    auto it = std::find_if(list.begin(), list.end(),
                           [line](const Bookmark &b) { return b.line == line; });
    if (it != list.end()) {
        list.erase(it);
        if (list.isEmpty())
            m_bookmarks.remove(filePath);
        saveSettings();
        emit bookmarksChanged(filePath);
        emit bookmarkRemoved(filePath, line);
    }
}

void BookmarkManager::toggleBookmark(const QString &filePath, int line, const QString &preview)
{
    if (hasBookmark(filePath, line))
        removeBookmark(filePath, line);
    else
        addBookmark(filePath, line, preview);
}

bool BookmarkManager::hasBookmark(const QString &filePath, int line) const
{
    if (!m_bookmarks.contains(filePath))
        return false;
    for (const Bookmark &b : m_bookmarks.value(filePath)) {
        if (b.line == line)
            return true;
    }
    return false;
}

void BookmarkManager::clearBookmarks(const QString &filePath)
{
    if (m_bookmarks.remove(filePath) > 0) {
        saveSettings();
        emit bookmarksChanged(filePath);
    }
}

void BookmarkManager::clearAllBookmarks()
{
    m_bookmarks.clear();
    QSettings settings;
    settings.remove(QStringLiteral("bookmarks"));
    emit bookmarksChanged(QString());
}

QList<Bookmark> BookmarkManager::bookmarksForFile(const QString &filePath) const
{
    return m_bookmarks.value(filePath);
}

QList<Bookmark> BookmarkManager::allBookmarks() const
{
    QList<Bookmark> all;
    for (const QList<Bookmark> &list : m_bookmarks) {
        all.append(list);
    }
    std::sort(all.begin(), all.end(), [](const Bookmark &a, const Bookmark &b) {
        if (a.filePath != b.filePath)
            return a.filePath < b.filePath;
        return a.line < b.line;
    });
    return all;
}

Bookmark BookmarkManager::nextBookmark(const QString &filePath, int currentLine) const
{
    if (!m_bookmarks.contains(filePath))
        return Bookmark();

    const QList<Bookmark> &list = m_bookmarks.value(filePath);
    for (const Bookmark &b : list) {
        if (b.line > currentLine)
            return b;
    }
    // Wrap to first
    if (!list.isEmpty())
        return list.first();
    return Bookmark();
}

Bookmark BookmarkManager::prevBookmark(const QString &filePath, int currentLine) const
{
    if (!m_bookmarks.contains(filePath))
        return Bookmark();

    const QList<Bookmark> &list = m_bookmarks.value(filePath);
    for (int i = list.size() - 1; i >= 0; --i) {
        if (list[i].line < currentLine)
            return list[i];
    }
    // Wrap to last
    if (!list.isEmpty())
        return list.last();
    return Bookmark();
}

void BookmarkManager::saveSettings()
{
    QSettings settings;
    QJsonObject root;
    for (auto it = m_bookmarks.constBegin(); it != m_bookmarks.constEnd(); ++it) {
        QJsonArray arr;
        for (const Bookmark &b : it.value()) {
            QJsonObject obj;
            obj["line"] = b.line;
            obj["preview"] = b.previewText;
            obj["timestamp"] = b.timestamp.toString(Qt::ISODate);
            arr.append(obj);
        }
        root[it.key()] = arr;
    }
    QJsonDocument doc(root);
    settings.setValue(QStringLiteral("bookmarks"), doc.toJson(QJsonDocument::Compact));
}

void BookmarkManager::loadSettings()
{
    QSettings settings;
    QByteArray data = settings.value(QStringLiteral("bookmarks")).toByteArray();
    if (data.isEmpty())
        return;

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull() || !doc.isObject())
        return;

    QJsonObject root = doc.object();
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        QString filePath = it.key();
        QJsonArray arr = it.value().toArray();
        QList<Bookmark> list;
        for (const QJsonValue &val : arr) {
            QJsonObject obj = val.toObject();
            Bookmark b;
            b.line = obj["line"].toInt();
            b.filePath = filePath;
            b.previewText = obj["preview"].toString();
            b.timestamp = QDateTime::fromString(obj["timestamp"].toString(), Qt::ISODate);
            list.append(b);
        }
        std::sort(list.begin(), list.end(), [](const Bookmark &a, const Bookmark &b) {
            return a.line < b.line;
        });
        m_bookmarks[filePath] = list;
    }
}

// ============================================================================

BookmarkGutter::BookmarkGutter(QWidget *parent)
    : QWidget(parent)
{
    setFixedWidth(16);
    setMouseTracking(true);
}

void BookmarkGutter::setBookmarks(const QList<int> &lines)
{
    m_bookmarkLines = lines;
    std::sort(m_bookmarkLines.begin(), m_bookmarkLines.end());
    update();
}

void BookmarkGutter::setLineCount(int count)
{
    m_lineCount = count;
    update();
}

void BookmarkGutter::paintEvent(QPaintEvent *e)
{
    QPainter painter(this);
    painter.fillRect(e->rect(), palette().color(QPalette::Base));

    if (m_bookmarkLines.isEmpty() || m_lineCount == 0)
        return;

    QFontMetrics fm(font());
    int lineHeight = fm.height();

    for (int line : m_bookmarkLines) {
        if (line < 0 || line >= m_lineCount)
            continue;
        int y = line * lineHeight;
        if (y + lineHeight < e->rect().top() || y > e->rect().bottom())
            continue;

        // Draw bookmark indicator (circle)
        QRectF circle(4, y + 2, 8, 8);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(palette().color(QPalette::Highlight));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(circle);
    }
}

void BookmarkGutter::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;

    QFontMetrics fm(font());
    int lineHeight = fm.height();
    int line = e->position().y() / lineHeight;

    if (line >= 0 && line < m_lineCount) {
        bool add = !m_bookmarkLines.contains(line);
        emit bookmarkClicked(line, add);
    }
}