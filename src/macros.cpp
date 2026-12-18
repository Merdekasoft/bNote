#include "macros.h"

#include "translator.h"
#include "editor.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QSettings>
#include <QStandardPaths>
#include <QTextCursor>
#include <QTextDocument>

MacroRecorder::MacroRecorder(QObject *parent)
    : QObject(parent)
{
}

void MacroRecorder::startRecording(const QString &name)
{
    if (m_recording)
        return;

    m_recording = true;
    m_currentMacro = new Macro;
    m_currentMacro->name = name;
    m_currentMacro->created = QDateTime::currentDateTime();
    m_currentMacro->modified = m_currentMacro->created;

    emit recordingStarted(name);
}

void MacroRecorder::stopRecording()
{
    if (!m_recording || !m_currentMacro)
        return;

    m_recording = false;
    m_currentMacro->modified = QDateTime::currentDateTime();
    Macro macro = *m_currentMacro;
    delete m_currentMacro;
    m_currentMacro = nullptr;

    emit recordingStopped(macro);
}

void MacroRecorder::discardRecording()
{
    if (!m_recording)
        return;

    m_recording = false;
    delete m_currentMacro;
    m_currentMacro = nullptr;

    emit recordingDiscarded();
}

void MacroRecorder::recordAction(const MacroAction &action)
{
    if (!m_recording || !m_currentMacro)
        return;

    // Skip recording certain actions to avoid noise
    if (action.type == MacroAction::MoveCursor && m_currentMacro->actions.isEmpty())
        return; // Don't record initial cursor position

    m_currentMacro->actions.append(action);
}

// ============================================================================

MacroPlayer::MacroPlayer(QObject *parent)
    : QObject(parent)
{
    loadMacros();
}

void MacroPlayer::playMacro(const Macro &macro, Editor *editor)
{
    if (!editor || macro.actions.isEmpty())
        return;

    QTextCursor cursor = editor->textCursor();
    cursor.beginEditBlock();
    for (const MacroAction &action : macro.actions) {
        executeAction(action, editor);
    }
    cursor.endEditBlock();

    emit macroPlayed(macro.name);
}

void MacroPlayer::playMacro(const QString &name, Editor *editor)
{
    Macro *m = macroByName(name);
    if (!m) {
        emit macroError(TR("Macro not found: %1").arg(name));
        return;
    }
    m->useCount++;
    playMacro(*m, editor);
}

void MacroPlayer::loadMacros()
{
    m_macros.clear();

    QDir dir(macrosDir());
    if (!dir.exists())
        return;

    QStringList files = dir.entryList(QStringList() << QStringLiteral("*.json"), QDir::Files);
    for (const QString &file : files) {
        QFile f(dir.filePath(file));
        if (!f.open(QIODevice::ReadOnly))
            continue;

        QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        f.close();

        if (doc.isNull() || !doc.isObject())
            continue;

        QJsonObject obj = doc.object();
        Macro m;
        m.name = obj["name"].toString();
        m.description = obj["description"].toString();
        m.created = QDateTime::fromString(obj["created"].toString(), Qt::ISODate);
        m.modified = QDateTime::fromString(obj["modified"].toString(), Qt::ISODate);
        m.useCount = obj["useCount"].toInt();

        QJsonArray arr = obj["actions"].toArray();
        for (const QJsonValue &val : arr) {
            QJsonObject aobj = val.toObject();
            MacroAction action;
            action.type = static_cast<MacroAction::Type>(aobj["type"].toInt());
            action.text = aobj["text"].toString();
            action.cursorPosition = aobj["cursorPosition"].toInt();
            action.anchorPosition = aobj["anchorPosition"].toInt();
            action.shortcut = QKeySequence(aobj["shortcut"].toString());
            action.actionId = aobj["actionId"].toString();
            action.data = aobj["data"].toObject().toVariantMap();
            m.actions.append(action);
        }

        m_macros.append(m);
    }
}

void MacroPlayer::saveMacros()
{
    QDir dir(macrosDir());
    if (!dir.exists())
        dir.mkpath(QStringLiteral("."));

    for (const Macro &m : m_macros) {
        QString safeName = m.name;
        safeName.replace(QRegularExpression(QStringLiteral("[^a-zA-Z0-9_-]")), QStringLiteral("_"));
        QString filePath = dir.filePath(safeName + QStringLiteral(".json"));

        QJsonObject obj;
        obj["name"] = m.name;
        obj["description"] = m.description;
        obj["created"] = m.created.toString(Qt::ISODate);
        obj["modified"] = m.modified.toString(Qt::ISODate);
        obj["useCount"] = m.useCount;

        QJsonArray arr;
        for (const MacroAction &action : m.actions) {
            QJsonObject aobj;
            aobj["type"] = static_cast<int>(action.type);
            aobj["text"] = action.text;
            aobj["cursorPosition"] = action.cursorPosition;
            aobj["anchorPosition"] = action.anchorPosition;
            aobj["shortcut"] = action.shortcut.toString(QKeySequence::PortableText);
            aobj["actionId"] = action.actionId;
            aobj["data"] = QJsonObject::fromVariantMap(action.data);
            arr.append(aobj);
        }
        obj["actions"] = arr;

        QJsonDocument doc(obj);
        QFile file(filePath);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(doc.toJson(QJsonDocument::Indented));
            file.close();
        }
    }
}

void MacroPlayer::addMacro(const Macro &macro)
{
    // Check for duplicate name
    for (int i = 0; i < m_macros.size(); ++i) {
        if (m_macros[i].name == macro.name) {
            m_macros[i] = macro;
            saveMacros();
            return;
        }
    }
    m_macros.append(macro);
    saveMacros();
}

void MacroPlayer::removeMacro(const QString &name)
{
    for (int i = 0; i < m_macros.size(); ++i) {
        if (m_macros[i].name == name) {
            m_macros.removeAt(i);
            saveMacros();
            // Delete file
            QString safeName = name;
            safeName.replace(QRegularExpression(QStringLiteral("[^a-zA-Z0-9_-]")), QStringLiteral("_"));
            QFile::remove(QDir(macrosDir()).filePath(safeName + QStringLiteral(".json")));
            return;
        }
    }
}

Macro *MacroPlayer::macroByName(const QString &name)
{
    for (int i = 0; i < m_macros.size(); ++i) {
        if (m_macros[i].name == name)
            return &m_macros[i];
    }
    return nullptr;
}

QString MacroPlayer::macrosDir() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/macros");
}

void MacroPlayer::executeAction(const MacroAction &action, Editor *editor)
{
    QTextCursor cursor = editor->textCursor();
    switch (action.type) {
    case MacroAction::InsertText:
        if (!action.text.isEmpty())
            cursor.insertText(action.text);
        break;

    case MacroAction::DeleteText:
        if (action.text.isEmpty())
            cursor.deleteChar();
        else {
            cursor.setPosition(action.cursorPosition);
            cursor.setPosition(action.cursorPosition + action.text.length(), QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
        }
        break;

    case MacroAction::MoveCursor:
        cursor.setPosition(action.cursorPosition);
        break;

    case MacroAction::SelectText:
        cursor.setPosition(action.cursorPosition);
        cursor.setPosition(action.anchorPosition, QTextCursor::KeepAnchor);
        break;

    case MacroAction::Cut:
        editor->cut();
        break;

    case MacroAction::Copy:
        editor->copy();
        break;

    case MacroAction::Paste:
        editor->paste();
        break;

    case MacroAction::Undo:
        editor->document()->undo(&cursor);
        break;

    case MacroAction::Redo:
        editor->document()->redo(&cursor);
        break;

    case MacroAction::Find:
        // Would need access to find bar
        break;

    case MacroAction::Replace:
        // Would need access to find bar
        break;

    case MacroAction::CustomAction:
        // Trigger custom action by ID
        if (!action.actionId.isEmpty()) {
            // Find action in application - simplified
            // This would need a proper action registry
        }
        break;
    }
    editor->setTextCursor(cursor);
}