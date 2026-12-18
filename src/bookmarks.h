#pragma once

#include <QObject>
#include <QDateTime>
#include <QWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QList>
#include <QMap>
#include <QSettings>

struct Bookmark {
    int line = 0;
    QString filePath;
    QString previewText;
    QDateTime timestamp;
};

class BookmarkManager : public QObject
{
    Q_OBJECT
public:
    explicit BookmarkManager(QObject *parent = nullptr);

    void addBookmark(const QString &filePath, int line, const QString &preview);
    void removeBookmark(const QString &filePath, int line);
    void toggleBookmark(const QString &filePath, int line, const QString &preview);
    bool hasBookmark(const QString &filePath, int line) const;
    void clearBookmarks(const QString &filePath);
    void clearAllBookmarks();

    QList<Bookmark> bookmarksForFile(const QString &filePath) const;
    QList<Bookmark> allBookmarks() const;

    // Navigation
    Bookmark nextBookmark(const QString &filePath, int currentLine) const;
    Bookmark prevBookmark(const QString &filePath, int currentLine) const;

    void saveSettings();
    void loadSettings();

signals:
    void bookmarksChanged(const QString &filePath);
    void bookmarkAdded(const Bookmark &bm);
    void bookmarkRemoved(const QString &filePath, int line);

private:
    QMap<QString, QList<Bookmark>> m_bookmarks; // filePath -> bookmarks
    void loadBookmarks(const QString &filePath);
};

class BookmarkGutter : public QWidget
{
    Q_OBJECT
public:
    explicit BookmarkGutter(QWidget *parent = nullptr);
    void setBookmarks(const QList<int> &lines);
    void setLineCount(int count);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;

signals:
    void bookmarkClicked(int line, bool add);

private:
    QList<int> m_bookmarkLines;
    int m_lineCount = 0;
};