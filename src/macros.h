#pragma once

#include <QDateTime>
#include <QObject>
#include <QTextCursor>
#include <QKeySequence>
#include <QList>
#include <QMap>
#include <QSettings>

class Editor;

struct MacroAction {
    enum Type {
        InsertText,
        DeleteText,
        MoveCursor,
        SelectText,
        Cut,
        Copy,
        Paste,
        Undo,
        Redo,
        Find,
        Replace,
        CustomAction
    };

    Type type = InsertText;
    QString text;           // For insert/delete
    int cursorPosition = 0; // For move
    int anchorPosition = 0; // For selection
    QKeySequence shortcut;  // For custom action
    QString actionId;       // Custom action identifier
    QVariantMap data;       // Additional data
};

struct Macro {
    QString name;
    QString description;
    QList<MacroAction> actions;
    QDateTime created;
    QDateTime modified;
    int useCount = 0;
};

class MacroRecorder : public QObject
{
    Q_OBJECT
public:
    explicit MacroRecorder(QObject *parent = nullptr);

    void startRecording(const QString &name);
    void stopRecording();
    void discardRecording();
    bool isRecording() const { return m_recording; }
    Macro *currentMacro() { return m_currentMacro; }

    // Called by editor for each action
    void recordAction(const MacroAction &action);

signals:
    void recordingStarted(const QString &name);
    void recordingStopped(const Macro &macro);
    void recordingDiscarded();

private:
    bool m_recording = false;
    Macro *m_currentMacro = nullptr;
};

class MacroPlayer : public QObject
{
    Q_OBJECT
public:
    explicit MacroPlayer(QObject *parent = nullptr);

    void playMacro(const Macro &macro, Editor *editor);
    void playMacro(const QString &name, Editor *editor);

    // Load/save macros
    void loadMacros();
    void saveMacros();
    void addMacro(const Macro &macro);
    void removeMacro(const QString &name);
    QList<Macro> macros() const { return m_macros; }
    Macro *macroByName(const QString &name);

signals:
    void macroPlayed(const QString &name);
    void macroError(const QString &message);

private:
    QList<Macro> m_macros;
    QString macrosDir() const;
    void executeAction(const MacroAction &action, Editor *editor);
};