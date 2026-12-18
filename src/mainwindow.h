#pragma once

#include "editor.h"
#include "findbar.h"
#include "statusbar.h"
#include "theme.h"
#include "thememanager.h"
#include "titlebar.h"
#include "translator.h"

#include "bookmarks.h"
#include "buildbar.h"
#include "buildsystem.h"
#include "commandpalette.h"
#include "findinfiles.h"
#include "gotoanything.h"
#include "macros.h"
#include "minimap.h"
#include "preferencesdialog.h"
#include "projectsidebar.h"
#include "sessionmanager.h"
#include "snippets.h"
#include "minimap.h"

#include <QFileSystemWatcher>
#include <QMessageBox>
#include <QSet>
#include <QStackedWidget>
#include <QTimer>
#include <QWidget>

class QActionGroup;
class QMenu;
class QMenuBar;
class QTabWidget;
class QSplitter;

class MainWindow : public QWidget
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    // Opens the files (or a fresh empty tab when the list is empty and nothing is open).
    void openFiles(const QStringList &paths);

    int tabCount() const;
    Editor *editorAt(int index) const;
    Editor *current() const;
    Editor *currentEditor() const { return current(); }
    void newTab();
    const Theme &theme() const { return m_theme; }

signals:
    void editorCreated(Editor *editor);

protected:
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    bool eventFilter(QObject *obj, QEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    // construction
    void createActions();
    void createUi();
    void createMenus();
    void connectStatusMenus();
    void loadSettings();
    void saveSettings();

    // appearance
    void retranslate();
    void applyTheme();
    void applyLanguage(Tr::Lang lang);
    void applyEditorSettings(Editor *e);
    void applyFont();

    // documents
    Editor *createEditor();
    void addEditorTab(Editor *e);
    void updateTabBarVisibility();
    bool openFile(const QString &path);
    bool loadInto(Editor *e, const QString &path);
    bool maybeSave(Editor *e);
    bool saveEditor(Editor *e, bool saveAs);
    bool saveAll();
    void closeTab(int index);
    bool closeEditor(Editor *e);
    void closeOtherTabs(Editor *keep);
    QString displayName(const Editor *e) const;
    void updateTabTitle(Editor *e);
    void updateTitle();
    void updateStatus();
    void updateActionStates();
    void showTabContextMenu(const QPoint &pos);
    void showEditorContextMenu(Editor *e, const QPoint &globalPos);
    void showUnsavedChanges(Editor *e);

    // external changes
    void onFileChanged(const QString &path);
    void processExternalChanges();
    void reloadEditor(Editor *e);

    // search
    void showFind(bool replace);
    void hideFind();
    void onSearchChanged();
    void doFind(bool backward);
    void updateMatchInfo();

    // panel visibility
    void toggleProjectSidebar();
    void toggleBottomPanel();
    void toggleFindInFilesPanel();
    void toggleOutputPanel();
    void showBuildBar();
    void hideBuildBar();

    // misc
    void addRecent(const QString &path);
    void rebuildRecentMenu();
    void goToLine();
    void printCurrent();
    void chooseFont();
    void showAbout();
    void changeZoom(int delta);
    int zoomPercent() const;
    void toggleMaximize();
    Qt::Edges edgesAt(const QPoint &local) const;
    void updateResizeCursor(Qt::Edges edges);
    QString prettyDir(const QString &path) const;
    QString startDir() const;
    int messageBox(QMessageBox::Icon icon, const QString &text, const QString &info,
                   const QStringList &buttons, int defaultIndex, int cancelIndex);
    QAction *makeAction(const char *key, const char *icon = nullptr, const QKeySequence &ks = {});
    QMenu *makeMenu(const char *key, QMenu *parent);

    // project
    void saveProject();
    void switchProject(const QString &path);
    bool loadProject(const QString &path);

    // preferences dialogs
    void showKeyBindingsDialog();
    void showThemeColorSchemeDialog();
    void showShortcutsDialog();
    void showDiagnosticsDialog();

    // shortcut persistence
    void loadShortcuts();
    void saveShortcuts();

    // --- state ---
    Theme m_theme = themeManager().theme();
    Tr::Lang m_lang = Tr::Lang::English;

    bool m_wordWrap = false;
    bool m_lineNumbers = true;
    bool m_highlightLine = true;
    bool m_insertSpaces = true;
    bool m_autoIndent = true;
    int m_tabWidth = 4;
    QString m_fontFamily;
    int m_fontSize = 11;
    int m_untitledCounter = 0;
    QStringList m_recent;
    QString m_lastDir;

    // UI state persistence
    bool m_sidebarVisible = false;
    int m_sidebarWidth = 250;
    QByteArray m_hSplitterState;
    bool m_bottomPanelVisible = false;
    int m_bottomPanelTab = 0;
    bool m_buildBarVisible = false;
    bool m_minimapVisible = false;

    // --- widgets ---
    TitleBar *m_titleBar = nullptr;
    QTabWidget *m_tabWidget = nullptr;        // Global tab bar (Sublime style)
    QSplitter *m_hSplitter = nullptr;         // horizontal: sidebar | tab widget (editors) | minimap
    ProjectSidebar *m_projectSidebar = nullptr;
    Minimap *m_minimap = nullptr;
    QTabWidget *m_bottomPanel = nullptr;      // Output, Errors, Find Results
    BuildPanel *m_buildPanel = nullptr;       // Build output/errors (in bottom panel)
    FindInFiles *m_findInFilesPanel = nullptr; // Find in Files results (in bottom panel)
    FindBar *m_findBar = nullptr;
    BuildBar *m_buildBar = nullptr;
    StatusBar *m_status = nullptr;
    QMenu *m_mainMenu = nullptr;
    QMenu *m_recentMenu = nullptr;
    QMenuBar *m_menuBar = nullptr;
    QMenu *m_langMenu = nullptr;
    QMenu *m_tabWidthMenu = nullptr;
    QFileSystemWatcher m_watcher;
    QSet<QString> m_pendingExternal;
    QTimer m_infoTimer;

    // --- new features ---
    CommandPalette *m_commandPalette = nullptr;
    GotoAnything *m_gotoAnything = nullptr;
    BookmarkManager *m_bookmarkManager = nullptr;
    SnippetManager *m_snippetManager = nullptr;
    MacroRecorder *m_macroRecorder = nullptr;
    MacroPlayer *m_macroPlayer = nullptr;
    PreferencesDialog *m_preferencesDialog = nullptr;
    SessionManager *m_sessionManager = nullptr;

    // --- actions ---
    QList<QAction *> m_actions;
    QList<QMenu *> m_menus;
    QAction *m_actMenu = nullptr;
    QAction *m_actNew = nullptr, *m_actOpen = nullptr, *m_actSave = nullptr, *m_actSaveAs = nullptr,
            *m_actSaveAll = nullptr, *m_actPrint = nullptr, *m_actCloseTab = nullptr, *m_actQuit = nullptr;
    QAction *m_actUndo = nullptr, *m_actRedo = nullptr, *m_actCut = nullptr, *m_actCopy = nullptr,
            *m_actPaste = nullptr, *m_actSelectAll = nullptr, *m_actDeleteLine = nullptr,
            *m_actDuplicate = nullptr, *m_actMoveUp = nullptr, *m_actMoveDown = nullptr,
            *m_actUpper = nullptr, *m_actLower = nullptr, *m_actSort = nullptr;
    QAction *m_actFind = nullptr, *m_actReplace = nullptr, *m_actFindNext = nullptr,
            *m_actFindPrev = nullptr, *m_actGoToLine = nullptr;
    QAction *m_actWrap = nullptr, *m_actLineNumbers = nullptr, *m_actHighlightLine = nullptr,
            *m_actZoomIn = nullptr, *m_actZoomOut = nullptr, *m_actZoomReset = nullptr, *m_actFont = nullptr;
    QAction *m_actInsertSpaces = nullptr, *m_actAutoIndent = nullptr, *m_actAbout = nullptr;
    QAction *m_actClearRecent = nullptr;
    QAction *m_actMinimize = nullptr;
    QActionGroup *m_langGroup = nullptr;
    QActionGroup *m_tabWidthGroup = nullptr;
    QAction *m_langActs[Tr::LangCount] = {};
    QAction *m_tabWidthActs[4] = {};

    // --- new feature actions ---
    QAction *m_actCommandPalette = nullptr;
    QAction *m_actGotoAnything = nullptr;
    QAction *m_actToggleProjectSidebar = nullptr;
    QAction *m_actFindInFiles = nullptr;
    QAction *m_actToggleMinimap = nullptr;
    QAction *m_actToggleBookmarks = nullptr;
    QAction *m_actNextBookmark = nullptr;
    QAction *m_actPrevBookmark = nullptr;
    QAction *m_actClearBookmarks = nullptr;
    QAction *m_actSplitVertical = nullptr;
    QAction *m_actSplitHorizontal = nullptr;
    QAction *m_actUnsplit = nullptr;
    QAction *m_actFocusGroup1 = nullptr;
    QAction *m_actFocusGroup2 = nullptr;
    QAction *m_actInsertSnippet = nullptr;
    QAction *m_actManageSnippets = nullptr;
    QAction *m_actRecordMacro = nullptr;
    QAction *m_actPlayMacro = nullptr;
    QAction *m_actBuild = nullptr;
    QAction *m_actPreferences = nullptr;
    QAction *m_actAutoCloseBrackets = nullptr;
    QAction *m_actShowWhitespace = nullptr;
    QAction *m_actShowRulers = nullptr;
    QAction *m_actCodeFolding = nullptr;
    QAction *m_actMatchBrackets = nullptr;
    QAction *m_actMultiCursor = nullptr;
    QAction *m_actToggleBottomPanel = nullptr;
    QAction *m_actToggleOutput = nullptr;

    // Selection actions (TODO: implement multi-cursor add above/below, split into lines, expand selection)
    QAction *m_actAddCursorAbove = nullptr;
    QAction *m_actAddCursorBelow = nullptr;
    QAction *m_actSplitIntoLines = nullptr;
    QAction *m_actExpandSelection = nullptr;

    // Project actions (TODO: implement project open/save/switch)
    QAction *m_actOpenFolder = nullptr;
    QAction *m_actSaveProject = nullptr;
    QAction *m_actSwitchProject = nullptr;

    // Preferences actions (TODO: implement key bindings and theme/color scheme dialogs)
    QAction *m_actKeyBindings = nullptr;
    QAction *m_actThemeColorScheme = nullptr;

    // Help actions (TODO: implement shortcuts and diagnostics dialogs)
    QAction *m_actShortcuts = nullptr;
    QAction *m_actDiagnostics = nullptr;

    // --- new feature handlers ---
    void setupCommandPalette();
    void setupGotoAnything();
    void setupProjectSidebar();
    void setupFindInFiles();
    void setupMinimap();
    void setupBookmarks();
    void setupSplitView();
    void setupSnippets();
    void setupMacros();
    void setupBuildSystem();
    void setupPreferences();
    void setupSessionManager();
    void restoreSession();
    void saveSession();

    // --- resize / cursor handling for the frameless window ---
    bool m_resizeCursorActive = false;
    Qt::CursorShape m_resizeCursorShape = Qt::ArrowCursor;
};
