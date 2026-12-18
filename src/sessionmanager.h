#pragma once

#include "editor.h"

#include <QObject>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTimer>
#include <QList>

struct EditorState {
    QString filePath;
    int untitledIndex = 0;
    bool modified = false;
    QString text;
    int cursorPosition = 0;
    int anchorPosition = 0;
    int scrollValue = 0;
    int hScrollValue = 0;
    Encoding encoding = Encoding::Utf8;
    LineEnding lineEnding = LineEnding::LF;
    Syntax syntax = Syntax::Plain;
};

class SessionManager : public QObject
{
    Q_OBJECT
public:
    explicit SessionManager(QObject *parent = nullptr);
    ~SessionManager();

    void saveSession(const QList<EditorState> &editors, int currentIndex);
    bool restoreSession(QList<EditorState> &editors, int &currentIndex);
    void clearSession();

    static QString sessionDir();
    static QString sessionFile();

signals:
    void sessionSaved();
    void sessionRestored(int count);

private:
    QTimer m_saveTimer;
    QString m_sessionFile;
    bool m_dirty = false;
    bool m_restoring = false;
    QList<EditorState> m_pendingEditors;
    int m_pendingCurrentIndex = 0;

    void saveNow();
    void ensureDir();
};

inline QString SessionManager::sessionDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/sessions");
}

inline QString SessionManager::sessionFile()
{
    return sessionDir() + QStringLiteral("/session.json");
}