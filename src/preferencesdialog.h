#pragma once

#include <QDialog>
#include <QTabWidget>
#include <QSettings>
#include <QMap>
#include "theme.h"
#include "translator.h"

class QFont;
class QColor;

class PreferencesDialog : public QDialog
{
    Q_OBJECT
public:
    explicit PreferencesDialog(QWidget *parent = nullptr);
    ~PreferencesDialog() override;

    // Settings accessors
    QString fontFamily() const;
    int fontSize() const;
    bool wordWrap() const;
    bool lineNumbers() const;
    bool highlightLine() const;
    bool insertSpaces() const;
    bool autoIndent() const;
    int tabWidth() const;
    bool minimapEnabled() const;
    bool rulersEnabled() const;
    QList<int> rulerColumns() const;
    bool visibleWhitespace() const;
    bool codeFolding() const;
    QString themeName() const;
    Tr::Lang language() const;

    void applyTheme(const Theme &theme);

    // Shortcut management
    QMap<QString, QKeySequence> shortcuts() const;
    void setShortcut(const QString &actionId, const QKeySequence &shortcut);

signals:
    void settingsChanged();

private:
    void setupUi();
    void loadSettings();
    void saveSettings();
    void applySettings();

    // Tab pages
    QWidget *createEditorPage();
    QWidget *createAppearancePage();
    QWidget *createBehaviorPage();
    QWidget *createShortcutsPage();
    QWidget *createAdvancedPage();

    QTabWidget *m_tabs = nullptr;
    QMap<QString, QWidget *> m_pages;
    QMap<QString, QKeySequence> m_shortcuts;
    QSettings m_settings;
};