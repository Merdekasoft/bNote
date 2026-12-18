#include "sessionmanager.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTimer>

SessionManager::SessionManager(QObject *parent)
    : QObject(parent)
    , m_sessionFile(sessionFile())
{
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(2000);
    connect(&m_saveTimer, &QTimer::timeout, this, &SessionManager::saveNow);
    ensureDir();
}

SessionManager::~SessionManager()
{
    if (m_dirty && !m_restoring)
        saveNow();
}

void SessionManager::ensureDir()
{
    QDir dir(sessionDir());
    if (!dir.exists())
        dir.mkpath(QStringLiteral("."));
}

void SessionManager::saveSession(const QList<EditorState> &editors, int currentIndex)
{
    m_pendingEditors = editors;
    m_pendingCurrentIndex = currentIndex;
    m_dirty = true;
    m_saveTimer.start();
}

void SessionManager::saveNow()
{
    if (!m_dirty || m_restoring)
        return;

    QJsonArray arr;
    for (const EditorState &state : qAsConst(m_pendingEditors)) {
        QJsonObject obj;
        obj["filePath"] = state.filePath;
        obj["untitledIndex"] = state.untitledIndex;
        obj["modified"] = state.modified;
        obj["text"] = state.text;
        obj["cursorPosition"] = state.cursorPosition;
        obj["anchorPosition"] = state.anchorPosition;
        obj["scrollValue"] = state.scrollValue;
        obj["hScrollValue"] = state.hScrollValue;
        obj["encoding"] = static_cast<int>(state.encoding);
        obj["lineEnding"] = static_cast<int>(state.lineEnding);
        obj["syntax"] = static_cast<int>(state.syntax);
        arr.append(obj);
    }

    QJsonObject root;
    root["editors"] = arr;
    root["currentIndex"] = m_pendingCurrentIndex;
    root["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);

    QJsonDocument doc(root);
    QFile file(m_sessionFile);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(doc.toJson(QJsonDocument::Indented));
        file.close();
        m_dirty = false;
        emit sessionSaved();
    }
}

bool SessionManager::restoreSession(QList<EditorState> &editors, int &currentIndex)
{
    m_restoring = true;
    QFile file(m_sessionFile);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        m_restoring = false;
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (doc.isNull() || !doc.isObject()) {
        m_restoring = false;
        return false;
    }

    QJsonObject root = doc.object();
    QJsonArray arr = root["editors"].toArray();
    currentIndex = root["currentIndex"].toInt(0);

    editors.clear();
    editors.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        QJsonObject obj = val.toObject();
        EditorState state;
        state.filePath = obj["filePath"].toString();
        state.untitledIndex = obj["untitledIndex"].toInt(0);
        state.modified = obj["modified"].toBool(false);
        state.text = obj["text"].toString();
        state.cursorPosition = obj["cursorPosition"].toInt(0);
        state.anchorPosition = obj["anchorPosition"].toInt(0);
        state.scrollValue = obj["scrollValue"].toInt(0);
        state.hScrollValue = obj["hScrollValue"].toInt(0);
        state.encoding = static_cast<Encoding>(obj["encoding"].toInt(static_cast<int>(Encoding::Utf8)));
        state.lineEnding = static_cast<LineEnding>(obj["lineEnding"].toInt(static_cast<int>(LineEnding::LF)));
        state.syntax = static_cast<Syntax>(obj["syntax"].toInt(static_cast<int>(Syntax::Plain)));
        editors.append(state);
    }

    m_restoring = false;
    emit sessionRestored(editors.size());
    return !editors.isEmpty();
}

void SessionManager::clearSession()
{
    QFile::remove(m_sessionFile);
    m_dirty = false;
    m_pendingEditors.clear();
    m_pendingCurrentIndex = 0;
}