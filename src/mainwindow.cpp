#include "mainwindow.h"

#include "icons.h"
#include "fileio.h"

#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontDialog>
#include <QInputDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLibraryInfo>
#include <QListWidget>
#include <QTableWidget>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTabBar>
#include <QTabWidget>
#include <QSplitter>
#include <QStackedWidget>
#include <QTextBlock>
#include <QTranslator>
#include <QUrl>
#include <QVBoxLayout>
#include <QWindow>

namespace {

constexpr int kResizeMargin = 6;
// Same window chrome as BeeShell: 6 px transparent edge and 10 px corners.
constexpr int kWindowMargin = 6;
constexpr int kWindowRadius = 10;
constexpr int kMaxRecent = 10;
constexpr int kDefaultFontSize = 11;
const int kTabWidths[4] = {2, 3, 4, 8};
const Encoding kEncodings[5] = {Encoding::Utf8, Encoding::Utf8Bom, Encoding::Utf16LE, Encoding::Utf16BE,
                                Encoding::Latin1};
const LineEnding kLineEndings[3] = {LineEnding::LF, LineEnding::CRLF, LineEnding::CR};

QString qtTranslationCode(Tr::Lang l)
{
    switch (l) {
    case Tr::Lang::Indonesian: return QStringLiteral("id");
    case Tr::Lang::Arabic: return QStringLiteral("ar");
    case Tr::Lang::Japanese: return QStringLiteral("ja");
    case Tr::Lang::Chinese: return QStringLiteral("zh_CN");
    case Tr::Lang::Sundanese: return QStringLiteral("su");
    case Tr::Lang::Javanese: return QStringLiteral("jv");
    default: return QString();
    }
}

// Style sheet for everything bNote does not paint itself. It reads only from Theme, so
// the tab bar, menus, scroll bars and tooltips always agree with the rest of the window.
QString styleSheetFor(const Theme &t)
{
    QString css = QStringLiteral(R"CSS(
QToolTip { background-color: @tooltipBg@; color: @tooltipFg@; border: 1px solid @outline@; padding: 4px 8px; }

QMenu { background-color: @menuBg@; color: @menuFg@; border: 1px solid @outline@; border-radius: 8px; padding: 6px; }
QMenu::item { padding: 6px 24px 6px 12px; border-radius: 6px; }
QMenu::item:selected { background-color: @menuSelected@; }
QMenu::item:disabled { color: @muted@; }
QMenu::separator { height: 1px; background: @menuSep@; margin: 4px 8px; }

QLabel { color: @fg@; }

QToolButton#TitleBtn { background: transparent; border: none; border-radius: 6px; }
QToolButton#TitleBtn:hover { background-color: @hover@; }
QToolButton#TitleBtn:pressed { background-color: @pressed@; }
QToolButton#TitleBtn::menu-indicator { image: none; }

QTabWidget#TabWidget::pane { border: none; background-color: @editorBg@; }
QTabBar { background-color: @tabBg@; }
QTabBar::tab { background-color: @tabBg@; color: @tabFg@; padding: 7px 14px; border: none; border-right: 1px solid @tabBorder@; }
QTabBar::tab:selected { background-color: @tabActiveBg@; color: @tabActiveFg@; }
QTabBar::tab:hover:!selected { background-color: @tabHoverBg@; }

QTabWidget#BottomPanel::pane { border: none; border-top: 1px solid @outline@; background-color: @surface@; }

QSplitter::handle { background-color: @outline@; }
QSplitter::handle:horizontal { width: 1px; }
QSplitter::handle:vertical { height: 1px; }

QScrollBar:vertical { background: transparent; width: 12px; margin: 0; }
QScrollBar:horizontal { background: transparent; height: 12px; margin: 0; }
QScrollBar::handle:vertical { background: @sb@; border-radius: 4px; min-height: 28px; margin: 2px; }
QScrollBar::handle:horizontal { background: @sb@; border-radius: 4px; min-width: 28px; margin: 2px; }
QScrollBar::handle:hover { background: @sbHover@; }
QScrollBar::handle:pressed { background: @sbPressed@; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
)CSS");

    const QList<QPair<QString, QColor>> tokens = {
        {QStringLiteral("@tooltipBg@"), t.tooltipBackground}, {QStringLiteral("@tooltipFg@"), t.tooltipForeground},
        {QStringLiteral("@outline@"), t.outline},             {QStringLiteral("@menuBg@"), t.menuBackground},
        {QStringLiteral("@menuFg@"), t.menuForeground},       {QStringLiteral("@menuSelected@"), t.menuSelected},
        {QStringLiteral("@menuSep@"), t.menuSeparator},       {QStringLiteral("@muted@"), t.onSurfaceVariant},
        {QStringLiteral("@fg@"), t.onSurface},                {QStringLiteral("@hover@"), t.hover},
        {QStringLiteral("@pressed@"), t.pressed},             {QStringLiteral("@editorBg@"), t.editorBackground},
        {QStringLiteral("@tabBg@"), t.tabBackground},         {QStringLiteral("@tabFg@"), t.tabForeground},
        {QStringLiteral("@tabBorder@"), t.tabBorder},         {QStringLiteral("@tabActiveBg@"), t.tabActiveBackground},
        {QStringLiteral("@tabActiveFg@"), t.tabActiveForeground},
        {QStringLiteral("@tabHoverBg@"), t.tabHoverBackground},
        {QStringLiteral("@surface@"), t.surface},             {QStringLiteral("@sb@"), t.scrollbarHandle},
        {QStringLiteral("@sbHover@"), t.scrollbarHandleHover},
        {QStringLiteral("@sbPressed@"), t.scrollbarHandlePressed},
    };
    for (const auto &tok : tokens)
        css.replace(tok.first, tok.second.name(QColor::HexRgb));
    return css;
}

} // namespace

// ===========================================================================
// construction
// ===========================================================================

MainWindow::MainWindow(QWidget *parent)
    // FramelessWindowHint seperti hive-qt. Di Wayland hanya hint ini yang membuat
    // Qt tidak meminta dekorasi server-side dari KWin; CustomizeWindowHint diabaikan
    // sehingga KWin tetap menggambar titlebar dan sudut membulatnya sendiri.
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint)
{
    Q_INIT_RESOURCE(resources); // static library: make sure the icon resource is linked in
    setObjectName(QStringLiteral("MainWindow"));
    // Latar tembus: sudut membulat digambar sendiri dengan tepi transparan.
    setAttribute(Qt::WA_TranslucentBackground, true);
    setMinimumSize(560, 380);
    resize(1000, 700);
    setAcceptDrops(true);
    setMouseTracking(true);
    setWindowIcon(QIcon(QStringLiteral(":/bnote.svg")));

    loadSettings();
    createActions();
    loadShortcuts();
    createMenus();
    createUi();
    connectStatusMenus();

    // Setup new features
    setupCommandPalette();
    setupGotoAnything();
    setupProjectSidebar();
    setupFindInFiles();
    setupMinimap();
    setupBookmarks();
    setupSplitView();
    setupSnippets();
    setupMacros();
    setupBuildSystem();
    setupPreferences();
    setupSessionManager();

    m_infoTimer.setSingleShot(true);
    m_infoTimer.setInterval(200);
    connect(&m_infoTimer, &QTimer::timeout, this, &MainWindow::updateMatchInfo);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &MainWindow::onFileChanged);

    // Connect to theme manager
    connect(&themeManager(), &ThemeManager::themeChanged, this, &MainWindow::applyTheme);

    applyLanguage(m_lang); // also retranslates
    applyTheme();
    rebuildRecentMenu();

    QSettings s;
    if (s.contains(QStringLiteral("geometry")))
        restoreGeometry(s.value(QStringLiteral("geometry")).toByteArray());

    qApp->installEventFilter(this);

    // Restore session (hot exit)
    restoreSession();
}

MainWindow::~MainWindow()
{
    if (m_resizeCursorActive)
        QGuiApplication::restoreOverrideCursor();
    saveSession();
}

void MainWindow::loadSettings()
{
    QSettings s;
    m_lang = Tr::fromCode(s.value(QStringLiteral("language")).toString(), Tr::detectSystem());
    m_wordWrap = s.value(QStringLiteral("wordWrap"), false).toBool();
    m_lineNumbers = s.value(QStringLiteral("lineNumbers"), true).toBool();
    m_highlightLine = s.value(QStringLiteral("highlightLine"), true).toBool();
    m_insertSpaces = s.value(QStringLiteral("insertSpaces"), true).toBool();
    m_autoIndent = s.value(QStringLiteral("autoIndent"), true).toBool();
    m_tabWidth = qBound(1, s.value(QStringLiteral("tabWidth"), 4).toInt(), 16);
    m_fontFamily = s.value(QStringLiteral("fontFamily"), QFontDatabase::systemFont(QFontDatabase::FixedFont).family()).toString();
    m_fontSize = qBound(6, s.value(QStringLiteral("fontSize"), kDefaultFontSize).toInt(), 48);
    m_recent = s.value(QStringLiteral("recent")).toStringList();
    m_lastDir = s.value(QStringLiteral("lastDir")).toString();

    // Panel visibility and splitter sizes
    bool sidebarVisible = s.value(QStringLiteral("sidebarVisible"), false).toBool();
    int sidebarWidth = s.value(QStringLiteral("sidebarWidth"), 250).toInt();
    QByteArray hSplitterState = s.value(QStringLiteral("hSplitterState")).toByteArray();
    bool bottomPanelVisible = s.value(QStringLiteral("bottomPanelVisible"), false).toBool();
    int bottomPanelTab = s.value(QStringLiteral("bottomPanelTab"), 0).toInt();
    bool buildBarVisible = s.value(QStringLiteral("buildBarVisible"), false).toBool();
    bool minimapVisible = s.value(QStringLiteral("minimapVisible"), false).toBool();

    // Store for apply in createUi
    m_sidebarVisible = sidebarVisible;
    m_sidebarWidth = sidebarWidth;
    m_hSplitterState = hSplitterState;
    m_bottomPanelVisible = bottomPanelVisible;
    m_bottomPanelTab = bottomPanelTab;
    m_buildBarVisible = buildBarVisible;
    m_minimapVisible = minimapVisible;

    Tr::setLanguage(m_lang);
}

void MainWindow::saveSettings()
{
    QSettings s;
    s.setValue(QStringLiteral("geometry"), saveGeometry());
    s.setValue(QStringLiteral("language"), Tr::code(m_lang));
    s.setValue(QStringLiteral("wordWrap"), m_wordWrap);
    s.setValue(QStringLiteral("lineNumbers"), m_lineNumbers);
    s.setValue(QStringLiteral("highlightLine"), m_highlightLine);
    s.setValue(QStringLiteral("insertSpaces"), m_insertSpaces);
    s.setValue(QStringLiteral("autoIndent"), m_autoIndent);
    s.setValue(QStringLiteral("tabWidth"), m_tabWidth);
    s.setValue(QStringLiteral("fontFamily"), m_fontFamily);
    s.setValue(QStringLiteral("fontSize"), m_fontSize);
    s.setValue(QStringLiteral("recent"), m_recent);
    s.setValue(QStringLiteral("lastDir"), m_lastDir);

    // Panel visibility and splitter sizes
    if (m_hSplitter)
        s.setValue(QStringLiteral("hSplitterState"), m_hSplitter->saveState());
    if (m_projectSidebar)
        s.setValue(QStringLiteral("sidebarVisible"), m_projectSidebar->isVisible());
    if (m_projectSidebar && m_projectSidebar->isVisible())
        s.setValue(QStringLiteral("sidebarWidth"), m_projectSidebar->width());
    if (m_bottomPanel)
        s.setValue(QStringLiteral("bottomPanelVisible"), m_bottomPanel->isVisible());
    if (m_bottomPanel)
        s.setValue(QStringLiteral("bottomPanelTab"), m_bottomPanel->currentIndex());
    s.setValue(QStringLiteral("buildBarVisible"), m_buildBar ? m_buildBar->isVisible() : false);
    if (m_minimap)
        s.setValue(QStringLiteral("minimapVisible"), m_minimap->isVisible());
    saveShortcuts();
}

QAction *MainWindow::makeAction(const char *key, const char *icon, const QKeySequence &ks)
{
    auto *a = new QAction(this);
    a->setProperty("trKey", QByteArray(key));
    if (icon)
        a->setProperty("iconName", QString::fromLatin1(icon));
    if (!ks.isEmpty())
        a->setShortcut(ks);
    a->setShortcutContext(Qt::WindowShortcut);
    addAction(a);
    m_actions << a;
    return a;
}

QMenu *MainWindow::makeMenu(const char *key, QMenu *parent)
{
    QMenu *m = parent->addMenu(QString());
    m->setProperty("trKey", QByteArray(key));
    m_menus << m;
    return m;
}

void MainWindow::createActions()
{
    const QKeySequence ctrl_alt_s(Qt::CTRL | Qt::ALT | Qt::Key_S);

    m_actMenu = makeAction("Menu", "menu");
    m_actNew = makeAction("New", "new", QKeySequence::New);
    connect(m_actNew, &QAction::triggered, this, &MainWindow::newTab);
    m_actOpen = makeAction("Open\u2026", "open", QKeySequence::Open);
    connect(m_actOpen, &QAction::triggered, [this] {
        QString path = QFileDialog::getOpenFileName(this, TR("Open File"), startDir());
        if (!path.isEmpty())
            openFile(path);
    });
    m_actSave = makeAction("Save", "save", QKeySequence::Save);
    connect(m_actSave, &QAction::triggered, this, [this] { if (auto *e = current()) saveEditor(e, false); });
    m_actSaveAs = makeAction("Save As\u2026", nullptr, QKeySequence::SaveAs);
    connect(m_actSaveAs, &QAction::triggered, this, [this] { if (auto *e = current()) saveEditor(e, true); });
    m_actSaveAll = makeAction("Save All", nullptr, ctrl_alt_s);
    connect(m_actSaveAll, &QAction::triggered, this, [this] { saveAll(); });
    m_actPrint = makeAction("Print\u2026", nullptr, QKeySequence::Print);
    connect(m_actPrint, &QAction::triggered, this, [this] { printCurrent(); });
    m_actCloseTab = makeAction("Close Tab", nullptr, QKeySequence(Qt::CTRL | Qt::Key_W));
    connect(m_actCloseTab, &QAction::triggered, this, [this] { if (auto *e = current()) closeEditor(e); });
    m_actQuit = makeAction("Quit", nullptr, QKeySequence(Qt::CTRL | Qt::Key_Q));
    connect(m_actQuit, &QAction::triggered, qApp, &QApplication::quit);

    // The editor itself handles these shortcuts; the actions only display them.
    auto displayOnly = [](QAction *a, const QKeySequence &ks) { a->setProperty("displaySc", QVariant::fromValue(ks)); };
    m_actUndo = makeAction("Undo", "undo");
    displayOnly(m_actUndo, QKeySequence(QKeySequence::Undo));
    m_actRedo = makeAction("Redo", "redo");
    displayOnly(m_actRedo, QKeySequence::keyBindings(QKeySequence::Redo).value(0));
    m_actCut = makeAction("Cut");
    displayOnly(m_actCut, QKeySequence(QKeySequence::Cut));
    m_actCopy = makeAction("Copy");
    displayOnly(m_actCopy, QKeySequence(QKeySequence::Copy));
    m_actPaste = makeAction("Paste");
    displayOnly(m_actPaste, QKeySequence(QKeySequence::Paste));
    m_actSelectAll = makeAction("Select All");
    displayOnly(m_actSelectAll, QKeySequence(QKeySequence::SelectAll));

    m_actDeleteLine = makeAction("Delete Line", nullptr, QKeySequence(Qt::CTRL | Qt::Key_D));
    m_actDuplicate = makeAction("Duplicate Line", nullptr, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_D));
    m_actMoveUp = makeAction("Move Line Up", nullptr, QKeySequence(Qt::ALT | Qt::Key_Up));
    m_actMoveDown = makeAction("Move Line Down", nullptr, QKeySequence(Qt::ALT | Qt::Key_Down));
    m_actUpper = makeAction("Uppercase", nullptr, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_U));
    m_actLower = makeAction("Lowercase", nullptr, QKeySequence(Qt::CTRL | Qt::Key_U));
    m_actSort = makeAction("Sort Lines", nullptr, QKeySequence(Qt::Key_F9));
    connect(m_actDeleteLine, &QAction::triggered, this, [this] { if (auto *e = current()) e->deleteLine(); });
    connect(m_actDuplicate, &QAction::triggered, this, [this] { if (auto *e = current()) e->duplicateLine(); });
    connect(m_actMoveUp, &QAction::triggered, this, [this] { if (auto *e = current()) e->moveLinesUp(); });
    connect(m_actMoveDown, &QAction::triggered, this, [this] { if (auto *e = current()) e->moveLinesDown(); });
    connect(m_actUpper, &QAction::triggered, this, [this] { if (auto *e = current()) e->toUpperCase(); });
    connect(m_actLower, &QAction::triggered, this, [this] { if (auto *e = current()) e->toLowerCase(); });
    connect(m_actSort, &QAction::triggered, this, [this] { if (auto *e = current()) e->sortLines(); });

    m_actFind = makeAction("Find\u2026", "search", QKeySequence::Find);
    connect(m_actFind, &QAction::triggered, this, [this] { showFind(false); });
    m_actReplace = makeAction("Replace\u2026", nullptr, QKeySequence(Qt::CTRL | Qt::Key_H));
    connect(m_actReplace, &QAction::triggered, this, [this] { showFind(true); });
    m_actFindNext = makeAction("Find Next", nullptr, QKeySequence(Qt::Key_F3));
    connect(m_actFindNext, &QAction::triggered, this, [this] { doFind(false); });
    m_actFindPrev = makeAction("Find Previous", nullptr, QKeySequence(Qt::SHIFT | Qt::Key_F3));
    connect(m_actFindPrev, &QAction::triggered, this, [this] { doFind(true); });
    m_actGoToLine = makeAction("Go to Line\u2026", nullptr, QKeySequence(Qt::CTRL | Qt::Key_G));
    connect(m_actGoToLine, &QAction::triggered, this, &MainWindow::goToLine);

    m_actWrap = makeAction("Word Wrap");
    m_actWrap->setCheckable(true);
    m_actWrap->setChecked(m_wordWrap);
    connect(m_actWrap, &QAction::toggled, this, [this](bool on) {
        m_wordWrap = on;
        for (int i = 0; i < tabCount(); ++i)
            editorAt(i)->setWrap(on);
    });
    m_actLineNumbers = makeAction("Line Numbers");
    m_actLineNumbers->setCheckable(true);
    m_actLineNumbers->setChecked(m_lineNumbers);
    connect(m_actLineNumbers, &QAction::toggled, this, [this](bool on) {
        m_lineNumbers = on;
        for (int i = 0; i < tabCount(); ++i)
            editorAt(i)->setShowLineNumbers(on);
    });
    m_actHighlightLine = makeAction("Highlight Current Line");
    m_actHighlightLine->setCheckable(true);
    m_actHighlightLine->setChecked(m_highlightLine);
    connect(m_actHighlightLine, &QAction::toggled, this, [this](bool on) {
        m_highlightLine = on;
        for (int i = 0; i < tabCount(); ++i)
            editorAt(i)->setHighlightCurrentLine(on);
    });
    m_actZoomIn = makeAction("Zoom In");
    m_actZoomIn->setShortcuts({QKeySequence(QKeySequence::ZoomIn), QKeySequence(Qt::CTRL | Qt::Key_Equal)});
    connect(m_actZoomIn, &QAction::triggered, this, [this] { changeZoom(1); });
    m_actZoomOut = makeAction("Zoom Out", nullptr, QKeySequence(QKeySequence::ZoomOut));
    connect(m_actZoomOut, &QAction::triggered, this, [this] { changeZoom(-1); });
    m_actZoomReset = makeAction("Reset Zoom", nullptr, QKeySequence(Qt::CTRL | Qt::Key_0));
    connect(m_actZoomReset, &QAction::triggered, this, [this] { changeZoom(0); });
    m_actFont = makeAction("Editor Font\u2026");
    connect(m_actFont, &QAction::triggered, this, &MainWindow::chooseFont);

    m_actInsertSpaces = makeAction("Insert Spaces Instead of Tabs");
    m_actInsertSpaces->setCheckable(true);
    m_actInsertSpaces->setChecked(m_insertSpaces);
    connect(m_actInsertSpaces, &QAction::toggled, this, [this](bool on) {
        m_insertSpaces = on;
        for (int i = 0; i < tabCount(); ++i)
            editorAt(i)->setInsertSpaces(on);
    });
    m_actAutoIndent = makeAction("Auto Indent");
    m_actAutoIndent->setCheckable(true);
    m_actAutoIndent->setChecked(m_autoIndent);
    connect(m_actAutoIndent, &QAction::toggled, this, [this](bool on) {
        m_autoIndent = on;
        for (int i = 0; i < tabCount(); ++i)
            editorAt(i)->setAutoIndent(on);
    });
    m_actAbout = makeAction("About bNote");
    connect(m_actAbout, &QAction::triggered, this, &MainWindow::showAbout);
    m_actClearRecent = makeAction("Clear Recent Files");
    connect(m_actClearRecent, &QAction::triggered, this, [this] {
        m_recent.clear();
        rebuildRecentMenu();
    });

    // hidden navigation actions
    auto hidden = [this](const QList<QKeySequence> &keys, auto fn) {
        auto *a = new QAction(this);
        a->setShortcuts(keys);
        addAction(a);
        connect(a, &QAction::triggered, this, fn);
    };
    hidden({QKeySequence(Qt::CTRL | Qt::Key_Tab), QKeySequence(Qt::CTRL | Qt::Key_PageDown)}, [this] {
        if (!m_tabWidget)
            return;
        const int n = tabCount();
        if (n > 1) {
            m_tabWidget->setCurrentIndex((m_tabWidget->currentIndex() + 1) % n);
        }
    });
    hidden({QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab), QKeySequence(Qt::CTRL | Qt::Key_PageUp)}, [this] {
        if (!m_tabWidget)
            return;
        const int n = tabCount();
        if (n > 1) {
            m_tabWidget->setCurrentIndex((m_tabWidget->currentIndex() + n - 1) % n);
        }
    });
    hidden({QKeySequence(Qt::Key_Escape)}, [this] {
        if (m_findBar && m_findBar->isVisible())
            hideFind();
        else if (m_buildBar && m_buildBar->isVisible())
            hideBuildBar();
        else if (m_bottomPanel && m_bottomPanel->isVisible())
            toggleBottomPanel();
    });

    // --- new feature actions ---
    m_actCommandPalette = makeAction("Command Palette\u2026", nullptr, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P));
    m_actGotoAnything = makeAction("Goto Anything\u2026", nullptr, QKeySequence(Qt::CTRL | Qt::Key_P));
    m_actToggleProjectSidebar = makeAction("Toggle Project Sidebar", nullptr, QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_K));
    m_actFindInFiles = makeAction("Find in Files\u2026", nullptr, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F));
    m_actToggleMinimap = makeAction("Toggle Minimap", nullptr, QKeySequence(Qt::CTRL | Qt::Key_M));
    m_actToggleMinimap->setCheckable(true);

    m_actToggleBookmarks = makeAction("Toggle Bookmarks", nullptr, QKeySequence(Qt::CTRL | Qt::Key_F2));
    m_actNextBookmark = makeAction("Next Bookmark", nullptr, QKeySequence(Qt::Key_F2));
    m_actPrevBookmark = makeAction("Previous Bookmark", nullptr, QKeySequence(Qt::SHIFT | Qt::Key_F2));
    m_actClearBookmarks = makeAction("Clear Bookmarks", nullptr, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F2));

    m_actSplitVertical = makeAction("Split Vertically", nullptr);
    m_actSplitVertical->setVisible(false);
    m_actSplitHorizontal = makeAction("Split Horizontally", nullptr);
    m_actSplitHorizontal->setVisible(false);
    m_actUnsplit = makeAction("Unsplit", nullptr);
    m_actUnsplit->setVisible(false);
    m_actFocusGroup1 = makeAction("Focus Group 1", nullptr);
    m_actFocusGroup1->setVisible(false);
    m_actFocusGroup2 = makeAction("Focus Group 2", nullptr);
    m_actFocusGroup2->setVisible(false);

    m_actInsertSnippet = makeAction("Insert Snippet\u2026", nullptr, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I));
    m_actManageSnippets = makeAction("Manage Snippets\u2026", nullptr, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N));

    m_actRecordMacro = makeAction("Record Macro", nullptr);
    m_actRecordMacro->setCheckable(true);
    m_actRecordMacro->setVisible(false);
    m_actPlayMacro = makeAction("Play Macro", nullptr);
    m_actPlayMacro->setVisible(false);

    m_actBuild = makeAction("Build", nullptr, QKeySequence(Qt::CTRL | Qt::Key_B));
    m_actPreferences = makeAction("Preferences\u2026", nullptr, QKeySequence(Qt::CTRL | Qt::Key_Comma));

    m_actAutoCloseBrackets = makeAction("Auto Close Brackets");
    m_actAutoCloseBrackets->setCheckable(true);
    m_actShowWhitespace = makeAction("Show Whitespace");
    m_actShowWhitespace->setCheckable(true);
    m_actShowRulers = makeAction("Show Rulers");
    m_actShowRulers->setCheckable(true);
    m_actCodeFolding = makeAction("Code Folding");
    m_actCodeFolding->setCheckable(true);
    m_actCodeFolding->setVisible(false);
    m_actMatchBrackets = makeAction("Match Brackets");
    m_actMatchBrackets->setCheckable(true);
    m_actMultiCursor = makeAction("Multi-Cursor");
    m_actMultiCursor->setCheckable(true);

    m_actToggleBottomPanel = makeAction("Toggle Bottom Panel", nullptr, QKeySequence(Qt::CTRL | Qt::Key_J));
    m_actToggleOutput = makeAction("Toggle Output", nullptr, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O));

    // Connect new feature actions
    connect(m_actCommandPalette, &QAction::triggered, this, [this] {
        if (m_commandPalette) m_commandPalette->show();
    });
    connect(m_actGotoAnything, &QAction::triggered, this, [this] {
        if (m_gotoAnything) m_gotoAnything->show();
    });
    connect(m_actToggleProjectSidebar, &QAction::triggered, this, [this] {
        toggleProjectSidebar();
    });
    connect(m_actFindInFiles, &QAction::triggered, this, [this] {
        toggleFindInFilesPanel();
    });
    connect(m_actToggleMinimap, &QAction::toggled, this, [this](bool on) {
        if (m_minimap) m_minimap->setVisible(on);
        // Also update all editors' minimap visibility
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(i));
            if (e)
                e->setMinimapEnabled(on);
        }
    });
    connect(m_actToggleBookmarks, &QAction::triggered, this, [this] {
        if (m_bookmarkManager && current()) {
            Editor *e = current();
            m_bookmarkManager->toggleBookmark(e->filePath, e->currentLine(), e->getLineText(e->currentLine()));
        }
    });
    connect(m_actNextBookmark, &QAction::triggered, this, [this] {
        if (m_bookmarkManager && current()) {
            Editor *e = current();
            Bookmark bm = m_bookmarkManager->nextBookmark(e->filePath, e->currentLine());
            if (bm.line > 0) {
                e->goToLine(bm.line);
                e->setFocus();
            }
        }
    });
    connect(m_actPrevBookmark, &QAction::triggered, this, [this] {
        if (m_bookmarkManager && current()) {
            Editor *e = current();
            Bookmark bm = m_bookmarkManager->prevBookmark(e->filePath, e->currentLine());
            if (bm.line > 0) {
                e->goToLine(bm.line);
                e->setFocus();
            }
        }
    });
    connect(m_actClearBookmarks, &QAction::triggered, this, [this] {
        if (m_bookmarkManager && current())
            m_bookmarkManager->clearBookmarks(current()->filePath);
    });
    // Split view actions - disabled in Sublime-style layout (single editor with tabs)
    connect(m_actSplitVertical, &QAction::triggered, this, [this] {
        // TODO: Implement split view in Sublime style if needed
    });
    connect(m_actSplitHorizontal, &QAction::triggered, this, [this] {
        // TODO: Implement split view in Sublime style if needed
    });
    connect(m_actUnsplit, &QAction::triggered, this, [this] {
        // TODO: Implement split view in Sublime style if needed
    });
    connect(m_actFocusGroup1, &QAction::triggered, this, [this] {
        // TODO: Implement split view in Sublime style if needed
    });
    connect(m_actFocusGroup2, &QAction::triggered, this, [this] {
        // TODO: Implement split view in Sublime style if needed
    });
    connect(m_actInsertSnippet, &QAction::triggered, this, [this] {
        if (!m_snippetManager || !current())
            return;
        Editor *e = current();
        QString language = syntaxName(e->syntax());
        QList<Snippet> snippets = m_snippetManager->snippetsForLanguage(language);
        if (snippets.isEmpty())
            return;

        QDialog dlg(this);
        dlg.setWindowTitle(TR("Insert Snippet"));
        dlg.resize(500, 400);
        auto *layout = new QVBoxLayout(&dlg);
        layout->setContentsMargins(12, 12, 12, 12);

        layout->addWidget(new QLabel(TR("Select a snippet to insert:"), &dlg));

        auto *list = new QListWidget(&dlg);
        for (const Snippet &snip : snippets) {
            auto *item = new QListWidgetItem(QStringLiteral("%1 — %2").arg(snip.trigger, snip.description));
            item->setData(Qt::UserRole, snip.trigger);
            list->addItem(item);
        }
        if (list->count() > 0)
            list->setCurrentRow(0);
        layout->addWidget(list);

        auto *btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        layout->addWidget(btnBox);

        if (dlg.exec() == QDialog::Accepted && list->currentItem()) {
            QString trigger = list->currentItem()->data(Qt::UserRole).toString();
            QTextCursor cursor = e->textCursor();
            m_snippetManager->expandSnippet(cursor, trigger, language);
        }
    });
    connect(m_actManageSnippets, &QAction::triggered, this, [this] {
        if (!m_snippetManager)
            return;

        QDialog dlg(this);
        dlg.setWindowTitle(TR("Manage Snippets"));
        dlg.resize(700, 500);
        auto *layout = new QVBoxLayout(&dlg);
        layout->setContentsMargins(12, 12, 12, 12);

        auto *langLabel = new QLabel(TR("Language:"), &dlg);
        auto *langCombo = new QComboBox(&dlg);
        langCombo->addItem(TR("Global"), QVariant::fromValue(QStringLiteral("global")));
        langCombo->addItem(TR("C++"), QVariant::fromValue(QStringLiteral("cpp")));
        langCombo->addItem(TR("Python"), QVariant::fromValue(QStringLiteral("python")));
        langCombo->addItem(TR("JavaScript"), QVariant::fromValue(QStringLiteral("javascript")));
        langCombo->addItem(TR("TypeScript"), QVariant::fromValue(QStringLiteral("typescript")));
        langCombo->addItem(TR("HTML"), QVariant::fromValue(QStringLiteral("html")));
        langCombo->addItem(TR("CSS"), QVariant::fromValue(QStringLiteral("css")));
        langCombo->addItem(TR("JSON"), QVariant::fromValue(QStringLiteral("json")));
        langCombo->addItem(TR("Shell"), QVariant::fromValue(QStringLiteral("shell")));

        auto *list = new QListWidget(&dlg);
        list->setAlternatingRowColors(true);

        auto refreshList = [&]() {
            list->clear();
            QString lang = langCombo->currentData().toString();
            QList<Snippet> snips = m_snippetManager->snippetsForLanguage(lang);
            for (const Snippet &snip : snips) {
                auto *item = new QListWidgetItem(QStringLiteral("%1 — %2").arg(snip.trigger, snip.description));
                item->setData(Qt::UserRole, snip.trigger);
                item->setData(Qt::UserRole + 1, snip.language);
                item->setToolTip(snip.content);
                list->addItem(item);
            }
        };

        connect(langCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [refreshList]() { refreshList(); });
        refreshList();
        layout->addWidget(langLabel);
        layout->addWidget(langCombo);
        layout->addWidget(list);

        auto *btnLayout = new QHBoxLayout;
        auto *btnAdd = new QPushButton(TR("Add"), &dlg);
        auto *btnRemove = new QPushButton(TR("Remove"), &dlg);
        btnLayout->addWidget(btnAdd);
        btnLayout->addWidget(btnRemove);
        btnLayout->addStretch();
        layout->addLayout(btnLayout);

        connect(btnAdd, &QPushButton::clicked, this, [this, &dlg, langCombo, list, refreshList]() {
            bool okTrigger, okContent, okDesc;
            QString trigger = QInputDialog::getText(&dlg, TR("Add Snippet"), TR("Trigger:"), QLineEdit::Normal, QString(), &okTrigger);
            if (!okTrigger || trigger.isEmpty())
                return;
            QString content = QInputDialog::getMultiLineText(&dlg, TR("Add Snippet"), TR("Content:"), QString(), &okContent);
            if (!okContent)
                return;
            QString desc = QInputDialog::getText(&dlg, TR("Add Snippet"), TR("Description:"), QLineEdit::Normal, trigger, &okDesc);
            if (!okDesc)
                return;
            QString lang = langCombo->currentData().toString();
            Snippet snip;
            snip.trigger = trigger;
            snip.content = content;
            snip.description = desc;
            snip.language = lang;
            m_snippetManager->addSnippet(snip);
            refreshList();
        });

        connect(btnRemove, &QPushButton::clicked, this, [this, list, refreshList]() {
            auto *item = list->currentItem();
            if (!item)
                return;
            QString trigger = item->data(Qt::UserRole).toString();
            QString lang = item->data(Qt::UserRole + 1).toString();
            if (QMessageBox::question(this, TR("Remove Snippet"),
                                      TR("Remove snippet '%1'?").arg(trigger),
                                      QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
                m_snippetManager->removeSnippet(trigger, lang);
                refreshList();
            }
        });

        auto *btnBox = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
        connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        layout->addWidget(btnBox);

        dlg.exec();
    });
    connect(m_actRecordMacro, &QAction::toggled, this, [this](bool on) {
        if (m_macroRecorder) {
            if (on) m_macroRecorder->startRecording("temp_macro");
            else m_macroRecorder->stopRecording();
        }
    });
    connect(m_actPlayMacro, &QAction::triggered, this, [this] {
        if (m_macroPlayer && current()) {
            Editor *e = current();
            Macro *macro = m_macroPlayer->macroByName("temp_macro");
            if (macro) {
                m_macroPlayer->playMacro(*macro, e);
            }
        }
    });
    connect(m_actBuild, &QAction::triggered, this, [this] {
        showBuildBar();
        if (m_buildPanel) {
            m_buildPanel->setProjectRoot(startDir());
            if (Editor *e = current())
                m_buildPanel->setCurrentFile(e->filePath, syntaxName(e->syntax()));
            m_buildPanel->startBuild();
        }
    });
    connect(m_actPreferences, &QAction::triggered, this, [this] {
        if (m_preferencesDialog) m_preferencesDialog->show();
    });
    connect(m_actAutoCloseBrackets, &QAction::toggled, this, [this](bool on) {
        for (int i = 0; i < tabCount(); ++i)
            editorAt(i)->setAutoCloseBrackets(on);
    });
    connect(m_actShowWhitespace, &QAction::toggled, this, [this](bool on) {
        for (int i = 0; i < tabCount(); ++i)
            editorAt(i)->setVisibleWhitespace(on);
    });
    connect(m_actShowRulers, &QAction::toggled, this, [this](bool on) {
        for (int i = 0; i < tabCount(); ++i)
            editorAt(i)->setRulersEnabled(on);
    });
    connect(m_actCodeFolding, &QAction::toggled, this, [this](bool on) {
        for (int i = 0; i < tabCount(); ++i)
            editorAt(i)->setCodeFolding(on);
    });
    connect(m_actMatchBrackets, &QAction::toggled, this, [this](bool on) {
        for (int i = 0; i < tabCount(); ++i)
            editorAt(i)->setBracketMatching(on);
    });
    connect(m_actMultiCursor, &QAction::toggled, this, [this](bool on) {
        if (!on) {
            for (int i = 0; i < tabCount(); ++i)
                editorAt(i)->clearMultiCursor();
        }
        // When enabling, multi-cursor is activated via specific commands (add cursor above/below, etc.)
    });
    connect(m_actToggleBottomPanel, &QAction::triggered, this, [this] {
        toggleBottomPanel();
    });
    connect(m_actToggleOutput, &QAction::triggered, this, [this] {
        toggleOutputPanel();
    });

    // --- Selection actions (connected to existing Editor methods) ---
    m_actAddCursorAbove = makeAction("Add Cursor Above");
    connect(m_actAddCursorAbove, &QAction::triggered, this, [this] {
        if (auto *e = current()) e->addCursorAbove();
    });
    m_actAddCursorBelow = makeAction("Add Cursor Below");
    connect(m_actAddCursorBelow, &QAction::triggered, this, [this] {
        if (auto *e = current()) e->addCursorBelow();
    });
    m_actSplitIntoLines = makeAction("Split into Lines");
    connect(m_actSplitIntoLines, &QAction::triggered, this, [this] {
        if (auto *e = current()) e->splitSelectionIntoLines();
    });
    m_actExpandSelection = makeAction("Expand Selection");
    connect(m_actExpandSelection, &QAction::triggered, this, [this] {
        if (auto *e = current()) e->selectNextOccurrence();
    });

    // --- Project actions (Open Folder connected; save/switch implemented with JSON) ---
    m_actOpenFolder = makeAction("Open Folder");
    connect(m_actOpenFolder, &QAction::triggered, this, [this] { toggleProjectSidebar(); });
    m_actSaveProject = makeAction("Save Project");
    connect(m_actSaveProject, &QAction::triggered, this, &MainWindow::saveProject);
    m_actSwitchProject = makeAction("Switch Project");
    connect(m_actSwitchProject, &QAction::triggered, this, [this] {
        QString path = QFileDialog::getOpenFileName(this, TR("Switch Project"), startDir(),
                                                    TR("bNote Project") + QStringLiteral(" (*.bnoteproj)"));
        if (!path.isEmpty())
            switchProject(path);
    });

    // --- Preferences actions (Preferences connected; key bindings/theme picker implemented) ---
    m_actKeyBindings = makeAction("Key Bindings");
    connect(m_actKeyBindings, &QAction::triggered, this, &MainWindow::showKeyBindingsDialog);
    m_actThemeColorScheme = makeAction("Theme / Color Scheme");
    connect(m_actThemeColorScheme, &QAction::triggered, this, &MainWindow::showThemeColorSchemeDialog);

    // --- Help actions ---
    m_actShortcuts = makeAction("Shortcuts");
    connect(m_actShortcuts, &QAction::triggered, this, &MainWindow::showShortcutsDialog);
    m_actDiagnostics = makeAction("Diagnostics");
    connect(m_actDiagnostics, &QAction::triggered, this, &MainWindow::showDiagnosticsDialog);
}

void MainWindow::createMenus()
{
    // Submenu dipakai bersama oleh menu hamburger dan menu global, jadi dibuat
    // sekali lalu disisipkan lewat menuAction().
    auto sharedMenu = [this](const char *key) {
        auto *m = new QMenu(this);
        m->setProperty("trKey", QByteArray(key));
        m_menus << m;
        return m;
    };

    m_langMenu = sharedMenu("Language");
    m_langGroup = new QActionGroup(this);
    for (int i = 0; i < Tr::LangCount; ++i) {
        const Tr::Lang l = Tr::Lang(i);
        m_langActs[i] = new QAction(Tr::nativeName(l), this);
        m_langActs[i]->setCheckable(true);
        m_langActs[i]->setChecked(l == m_lang);
        m_langGroup->addAction(m_langActs[i]);
        m_langMenu->addAction(m_langActs[i]);
        connect(m_langActs[i], &QAction::triggered, this, [this, l] { applyLanguage(l); });
    }

    m_tabWidthMenu = sharedMenu("Tab Width");
    m_tabWidthGroup = new QActionGroup(this);
    for (int i = 0; i < 4; ++i) {
        m_tabWidthActs[i] = new QAction(QString::number(kTabWidths[i]), this);
        m_tabWidthActs[i]->setCheckable(true);
        m_tabWidthActs[i]->setChecked(kTabWidths[i] == m_tabWidth);
        m_tabWidthGroup->addAction(m_tabWidthActs[i]);
        m_tabWidthMenu->addAction(m_tabWidthActs[i]);
        connect(m_tabWidthActs[i], &QAction::triggered, this, [this, i] {
            m_tabWidth = kTabWidths[i];
            for (int k = 0; k < tabCount(); ++k)
                editorAt(k)->setTabWidth(m_tabWidth);
            updateStatus();
        });
    }

    const auto fillFile = [this](QMenu *m) {
        m->addAction(m_actNew);
        m->addAction(m_actOpen);
        m->addAction(m_recentMenu->menuAction());
        m->addSeparator();
        m->addAction(m_actSave);
        m->addAction(m_actSaveAs);
        m->addSeparator();
        m->addAction(m_actCloseTab);
        m->addSeparator();
        m->addAction(m_actQuit);
    };
    const auto fillEdit = [this](QMenu *m) {
        m->addAction(m_actUndo);
        m->addAction(m_actRedo);
        m->addSeparator();
        m->addAction(m_actCut);
        m->addAction(m_actCopy);
        m->addAction(m_actPaste);
        m->addAction(m_actSelectAll);
    };
    const auto fillSelection = [this](QMenu *m) {
        m->addAction(m_actAddCursorAbove);
        m->addAction(m_actAddCursorBelow);
        m->addSeparator();
        m->addAction(m_actSplitIntoLines);
        m->addSeparator();
        m->addAction(m_actExpandSelection);
    };
    const auto fillFind = [this](QMenu *m) {
        m->addAction(m_actFind);
        m->addAction(m_actReplace);
        m->addSeparator();
        m->addAction(m_actFindInFiles);
    };
    const auto fillView = [this](QMenu *m) {
        m->addAction(m_actWrap);
        m->addSeparator();
        m->addAction(m_actZoomIn);
        m->addAction(m_actZoomOut);
        m->addAction(m_actZoomReset);
        m->addSeparator();
        m->addAction(m_actToggleProjectSidebar);
        m->addAction(m_actToggleMinimap);
        m->addSeparator();
        m->addAction(m_actSplitVertical);
        m->addAction(m_actSplitHorizontal);
        m->addAction(m_actUnsplit);
        m->addSeparator();
        m->addAction(m_actToggleBottomPanel);
        m->addAction(m_actToggleOutput);
    };
    const auto fillGoto = [this](QMenu *m) {
        m->addAction(m_actGoToLine);
        m->addAction(m_actGotoAnything);
    };
    const auto fillTools = [this](QMenu *m) {
        m->addAction(m_actCommandPalette);
        m->addSeparator();
        m->addAction(m_actRecordMacro);
        m->addAction(m_actPlayMacro);
        m->addSeparator();
        m->addAction(m_actInsertSnippet);
        m->addAction(m_actManageSnippets);
    };
    const auto fillProject = [this](QMenu *m) {
        m->addAction(m_actOpenFolder);
        m->addSeparator();
        m->addAction(m_actSaveProject);
        m->addAction(m_actSwitchProject);
    };
    const auto fillPrefs = [this](QMenu *m) {
        m->addAction(m_langMenu->menuAction());
        m->addAction(m_tabWidthMenu->menuAction());
        m->addSeparator();
        m->addAction(m_actInsertSpaces);
        m->addAction(m_actAutoIndent);
        m->addSeparator();
        m->addAction(m_actAutoCloseBrackets);
        m->addAction(m_actShowWhitespace);
        m->addAction(m_actShowRulers);
        m->addAction(m_actCodeFolding);
        m->addAction(m_actMatchBrackets);
        m->addAction(m_actMultiCursor);
        m->addSeparator();
        m->addAction(m_actPreferences);
        m->addAction(m_actKeyBindings);
        m->addAction(m_actThemeColorScheme);
    };
    const auto fillHelp = [this](QMenu *m) {
        m->addAction(m_actAbout);
        m->addSeparator();
        m->addAction(m_actShortcuts);
        m->addAction(m_actDiagnostics);
    };

    m_mainMenu = new QMenu(this);
    m_mainMenu->addAction(m_actNew);
    m_mainMenu->addAction(m_actOpen);
    m_recentMenu = makeMenu("Open Recent", m_mainMenu);
    m_mainMenu->addSeparator();
    m_mainMenu->addAction(m_actSave);
    m_mainMenu->addAction(m_actSaveAs);
    m_mainMenu->addAction(m_actSaveAll);
    m_mainMenu->addSeparator();
    m_mainMenu->addAction(m_actPrint);
    m_mainMenu->addSeparator();
    fillEdit(makeMenu("Edit", m_mainMenu));
    fillSelection(makeMenu("Selection", m_mainMenu));
    fillFind(makeMenu("Find", m_mainMenu));
    fillView(makeMenu("View", m_mainMenu));
    fillGoto(makeMenu("Goto", m_mainMenu));
    fillTools(makeMenu("Tools", m_mainMenu));
    fillProject(makeMenu("Project", m_mainMenu));
    fillPrefs(makeMenu("Preferences", m_mainMenu));
    m_mainMenu->addSeparator();
    m_mainMenu->addAction(m_actAbout);
    m_mainMenu->addSeparator();
    m_mainMenu->addAction(m_actCloseTab);
    m_mainMenu->addAction(m_actQuit);

    // Menu bar (native QMenuBar, diekspor ke global menu via DBusMenu).
    m_menuBar = new QMenuBar(this);
    auto barMenu = [this](const char *key) {
        QMenu *m = m_menuBar->addMenu(QString());
        m->setProperty("trKey", QByteArray(key));
        m_menus << m;
        return m;
    };
    fillFile(barMenu("File"));
    fillEdit(barMenu("Edit"));
    fillSelection(barMenu("Selection"));
    fillFind(barMenu("Find"));
    fillView(barMenu("View"));
    fillGoto(barMenu("Goto"));
    fillTools(barMenu("Tools"));
    fillProject(barMenu("Project"));
    fillPrefs(barMenu("Preferences"));
    fillHelp(barMenu("Help"));
    m_menuBar->setNativeMenuBar(true);
}

void MainWindow::createUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(kWindowMargin, kWindowMargin, kWindowMargin, kWindowMargin);
    root->setSpacing(0);

    m_titleBar = new TitleBar(this);
    m_titleBar->addLeft(m_actNew);
    m_titleBar->addLeft(m_actOpen);
    m_titleBar->addLeft(m_actSave);
    m_titleBar->addLeftSpacing(10);
    m_titleBar->addLeft(m_actUndo);
    m_titleBar->addLeft(m_actRedo);
    m_titleBar->addRight(m_actFind);
    connect(m_titleBar, &TitleBar::maximizeToggleRequested, this, [this] { toggleMaximize(); });
    root->addWidget(m_titleBar);

    // Global tab bar (Sublime Text style)
    m_tabWidget = new QTabWidget(this);
    m_tabWidget->setObjectName(QStringLiteral("TabWidget"));
    m_tabWidget->setDocumentMode(true);
    m_tabWidget->setMovable(true);
    m_tabWidget->setTabsClosable(true);
    m_tabWidget->setElideMode(Qt::ElideRight);
    m_tabWidget->tabBar()->setExpanding(false);
    m_tabWidget->tabBar()->setDrawBase(false);
    m_tabWidget->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);

    connect(m_tabWidget, &QTabWidget::currentChanged, this, [this](int idx) {
        if (idx >= 0 && idx < m_tabWidget->count()) {
            Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(idx));
            if (e) {
                e->setFocus();
                updateTitle();
                updateStatus();
                updateActionStates();
                if (m_findBar->isVisible())
                    updateMatchInfo();
                // Update minimap
                if (m_minimap)
                    m_minimap->setEditor(e);
                // Update build panel current file
                if (m_buildPanel && e && !e->filePath.isEmpty()) {
                    m_buildPanel->setProjectRoot(QFileInfo(e->filePath).absolutePath());
                    m_buildPanel->setCurrentFile(e->filePath, syntaxName(e->syntax()));
                }
            }
        }
    });

    connect(m_tabWidget, &QTabWidget::tabCloseRequested, this, [this](int idx) {
        Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(idx));
        if (e)
            closeEditor(e);
    });

    connect(m_tabWidget->tabBar(), &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        int idx = m_tabWidget->tabBar()->tabAt(pos);
        if (idx < 0)
            return;
        Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(idx));
        if (!e)
            return;

        QMenu menu(this);
        auto *save = menu.addAction(TR("Save"));
        connect(save, &QAction::triggered, this, [this, e] { saveEditor(e, false); });
        menu.addSeparator();
        auto *close = menu.addAction(TR("Close Tab"));
        connect(close, &QAction::triggered, this, [this, e] { closeEditor(e); });
        auto *others = menu.addAction(TR("Close Other Tabs"));
        others->setEnabled(tabCount() > 1);
        connect(others, &QAction::triggered, this, [this, e] { closeOtherTabs(e); });
        menu.addSeparator();
        auto *copyPath = menu.addAction(TR("Copy File Path"));
        copyPath->setEnabled(!e->filePath.isEmpty());
        connect(copyPath, &QAction::triggered, this, [e] { QGuiApplication::clipboard()->setText(e->filePath); });
        menu.exec(m_tabWidget->tabBar()->mapToGlobal(pos));
    });

    // Main horizontal splitter: sidebar | tab widget (tab bar + editors) | minimap
    m_hSplitter = new QSplitter(Qt::Horizontal, this);
    m_hSplitter->setObjectName(QStringLiteral("HSplitter"));
    m_hSplitter->setChildrenCollapsible(false);
    m_hSplitter->setHandleWidth(1);

    // Project sidebar (left)
    m_projectSidebar = new ProjectSidebar(this);
    m_projectSidebar->setMinimumWidth(180);
    m_projectSidebar->setMaximumWidth(500);
    connect(m_projectSidebar, &ProjectSidebar::fileOpened, this, &MainWindow::openFile);
    connect(m_projectSidebar, &ProjectSidebar::folderOpened, this, [this](const QString &path) {
        m_projectSidebar->setRootPath(path);
    });
    connect(m_projectSidebar, &ProjectSidebar::closeRequested, this, [this] {
        m_projectSidebar->setVisible(false);
        m_actToggleProjectSidebar->setChecked(false);
    });
    m_hSplitter->addWidget(m_projectSidebar);

    // Editor area (center): the tab widget owns the editors. An editor can only have
    // one parent, so it must not be added to a second container as well.
    m_hSplitter->addWidget(m_tabWidget);

    // Minimap (right)
    m_minimap = new Minimap(nullptr, this);
    m_minimap->setMinimumWidth(120);
    m_hSplitter->addWidget(m_minimap);

    m_hSplitter->setStretchFactor(0, 0);
    m_hSplitter->setStretchFactor(1, 1);
    m_hSplitter->setStretchFactor(2, 0);

    root->addWidget(m_hSplitter, 1);

    // Bottom panel (Output, Errors, Find Results)
    m_bottomPanel = new QTabWidget(this);
    m_bottomPanel->setObjectName(QStringLiteral("BottomPanel"));
    m_bottomPanel->setDocumentMode(true);
    m_bottomPanel->setTabsClosable(false);
    m_bottomPanel->setMinimumHeight(150);

    m_buildPanel = new BuildPanel(this);
    connect(m_buildPanel, &BuildPanel::openFileAt, this, [this](const QString &path, int line, int column) {
        openFile(path);
        if (Editor *e = current()) {
            if (line > 0)
                e->goToLine(line);
        }
    });
    m_bottomPanel->addTab(m_buildPanel, TR("Output"));

    m_findInFilesPanel = new FindInFiles(this);
    connect(m_findInFilesPanel, &FindInFiles::openFileAt, this, [this](const QString &path, int line, int column) {
        openFile(path);
        if (Editor *e = current()) {
            if (line > 0)
                e->goToLine(line);
        }
    });
    connect(m_findInFilesPanel, &FindInFiles::closeRequested, this, [this] {
        if (m_bottomPanel) {
            m_bottomPanel->hide();
            m_actToggleBottomPanel->setChecked(false);
        }
    });
    m_bottomPanel->addTab(m_findInFilesPanel, TR("Find Results"));

    root->addWidget(m_bottomPanel);

    // Find/Replace bar (hidden by default)
    m_findBar = new FindBar(this);
    m_findBar->hide();
    connect(m_findBar, &FindBar::searchChanged, this, &MainWindow::onSearchChanged);
    connect(m_findBar, &FindBar::findNext, this, [this] { doFind(false); });
    connect(m_findBar, &FindBar::findPrevious, this, [this] { doFind(true); });
    connect(m_findBar, &FindBar::closeRequested, this, &MainWindow::hideFind);
    connect(m_findBar, &FindBar::replaceOne, this, [this] {
        if (auto *e = current()) {
            e->replaceCurrent(m_findBar->options());
            updateMatchInfo();
        }
    });
    connect(m_findBar, &FindBar::replaceAllRequested, this, [this] {
        if (auto *e = current()) {
            const int n = e->replaceAll(m_findBar->options());
            updateMatchInfo();
            m_infoTimer.stop();
            m_findBar->setReplacedInfo(n);
        }
    });
    root->addWidget(m_findBar);

    // Build bar (hidden by default)
    m_buildBar = new BuildBar(this);
    m_buildBar->hide();
    connect(m_buildBar, &BuildBar::buildRequested, this, [this] {
        if (m_buildPanel) {
            m_bottomPanel->setCurrentWidget(m_buildPanel);
            if (!m_bottomPanel->isVisible())
                toggleBottomPanel();
            if (Editor *e = current())
                m_buildPanel->setCurrentFile(e->filePath, syntaxName(e->syntax()));
            m_buildPanel->startBuild();
        }
    });
    connect(m_buildBar, &BuildBar::closeRequested, this, &MainWindow::hideBuildBar);
    connect(m_buildBar, &BuildBar::buildConfigRequested, this, [this] {
        if (m_bottomPanel) {
            m_bottomPanel->setCurrentWidget(m_buildPanel);
            if (!m_bottomPanel->isVisible())
                toggleBottomPanel();
        }
    });
    root->addWidget(m_buildBar);

    m_status = new StatusBar(this);
    connect(m_status, &StatusBar::zoomResetRequested, this, [this] { m_actZoomReset->trigger(); });
    root->addWidget(m_status);

    // Restore splitter state
    if (!m_hSplitterState.isEmpty())
        m_hSplitter->restoreState(m_hSplitterState);

    // Apply saved visibility
    m_projectSidebar->setVisible(m_sidebarVisible);
    m_bottomPanel->setVisible(m_bottomPanelVisible);
    if (m_bottomPanelVisible && m_bottomPanelTab >= 0 && m_bottomPanelTab < m_bottomPanel->count())
        m_bottomPanel->setCurrentIndex(m_bottomPanelTab);
    m_buildBar->setVisible(m_buildBarVisible);

    // Set sidebar width if saved
    if (m_sidebarVisible && m_sidebarWidth > 0) {
        QList<int> sizes = m_hSplitter->sizes();
        if (sizes.size() >= 2) {
            sizes[0] = m_sidebarWidth;
            m_hSplitter->setSizes(sizes);
        }
    }

    // Create initial editor
    createEditor();
}

void MainWindow::connectStatusMenus()
{
    connect(m_status->syntaxMenu(), &QMenu::aboutToShow, this, [this] {
        QMenu *m = m_status->syntaxMenu();
        m->clear();
        Editor *e = current();
        if (!e)
            return;
        auto *grp = new QActionGroup(m);
        for (int i = 0; i < int(Syntax::Count); ++i) {
            QAction *a = m->addAction(syntaxName(Syntax(i)));
            a->setCheckable(true);
            a->setChecked(e->syntax() == Syntax(i));
            grp->addAction(a);
            connect(a, &QAction::triggered, this, [this, i] {
                if (auto *ed = current()) {
                    ed->setSyntax(Syntax(i));
                    updateStatus();
                }
            });
        }
    });

    connect(m_status->tabMenu(), &QMenu::aboutToShow, this, [this] {
        QMenu *m = m_status->tabMenu();
        m->clear();
        auto *grp = new QActionGroup(m);
        for (int w : kTabWidths) {
            QAction *a = m->addAction(QString::number(w));
            a->setCheckable(true);
            a->setChecked(w == m_tabWidth);
            grp->addAction(a);
            connect(a, &QAction::triggered, this, [this, w] {
                m_tabWidth = w;
                for (int k = 0; k < tabCount(); ++k)
                    editorAt(k)->setTabWidth(w);
                for (int k = 0; k < 4; ++k)
                    m_tabWidthActs[k]->setChecked(kTabWidths[k] == w);
                updateStatus();
            });
        }
        m->addSeparator();
        m->addAction(m_actInsertSpaces);
    });

    connect(m_status->lineEndingMenu(), &QMenu::aboutToShow, this, [this] {
        QMenu *m = m_status->lineEndingMenu();
        m->clear();
        Editor *e = current();
        if (!e)
            return;
        auto *grp = new QActionGroup(m);
        for (LineEnding le : kLineEndings) {
            QAction *a = m->addAction(lineEndingName(le));
            a->setCheckable(true);
            a->setChecked(e->lineEnding == le);
            grp->addAction(a);
            connect(a, &QAction::triggered, this, [this, le] {
                if (auto *ed = current(); ed && ed->lineEnding != le) {
                    ed->lineEnding = le;
                    ed->document()->setModified(true);
                    updateStatus();
                }
            });
        }
    });

    connect(m_status->encodingMenu(), &QMenu::aboutToShow, this, [this] {
        QMenu *m = m_status->encodingMenu();
        m->clear();
        Editor *e = current();
        if (!e)
            return;
        auto *grp = new QActionGroup(m);
        for (Encoding enc : kEncodings) {
            QAction *a = m->addAction(encodingName(enc));
            a->setCheckable(true);
            a->setChecked(e->encoding == enc);
            grp->addAction(a);
            connect(a, &QAction::triggered, this, [this, enc] {
                if (auto *ed = current(); ed && ed->encoding != enc) {
                    ed->encoding = enc;
                    ed->document()->setModified(true);
                    updateStatus();
                }
            });
        }
    });
}

// ===========================================================================
// appearance / language
// ===========================================================================

void MainWindow::applyLanguage(Tr::Lang lang)
{
    m_lang = lang;
    Tr::setLanguage(lang);
    for (int i = 0; i < Tr::LangCount; ++i) {
        if (m_langActs[i])
            m_langActs[i]->setChecked(Tr::Lang(i) == lang);
    }
    QGuiApplication::setLayoutDirection(Tr::isRtl(lang) ? Qt::RightToLeft : Qt::LeftToRight);

    // Qt's own dialog strings (file dialog, colour picker, ...) when a translation is installed.
    static QTranslator *qtTranslator = nullptr;
    if (qtTranslator) {
        QCoreApplication::removeTranslator(qtTranslator);
        delete qtTranslator;
        qtTranslator = nullptr;
    }
    const QString qtCode = qtTranslationCode(lang);
    if (!qtCode.isEmpty()) {
        auto *tr = new QTranslator(qApp);
        if (tr->load(QStringLiteral("qtbase_") + qtCode, QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
            QCoreApplication::installTranslator(tr);
            qtTranslator = tr;
        } else {
            delete tr;
        }
    }
    retranslate();
}

void MainWindow::retranslate()
{
    for (QAction *a : m_actions) {
        const QByteArray key = a->property("trKey").toByteArray();
        if (key.isEmpty())
            continue;
        const QString text = Tr::t(key.constData());
        QKeySequence sc = a->shortcut();
        const bool real = !sc.isEmpty();
        if (!real)
            sc = a->property("displaySc").value<QKeySequence>();

        QString label = text;
        if (!real && !sc.isEmpty())
            label += QLatin1Char('\t') + sc.toString(QKeySequence::NativeText);
        a->setText(label);

        QString tip = text;
        if (tip.endsWith(QChar(0x2026)))
            tip.chop(1);
        if (!sc.isEmpty())
            tip += QStringLiteral("  (") + sc.toString(QKeySequence::NativeText) + QLatin1Char(')');
        a->setToolTip(tip);
    }
    for (QMenu *m : m_menus)
        m->setTitle(Tr::t(m->property("trKey").toByteArray().constData()));

    m_findBar->retranslate();
    m_status->setTooltips(TR("Syntax Highlighting"), TR("Indentation"), TR("Line Endings"), TR("Encoding"),
                          TR("Reset Zoom"));
    for (int i = 0; i < tabCount(); ++i)
        updateTabTitle(editorAt(i));
    updateTitle();
    updateStatus();
    rebuildRecentMenu();
}
void MainWindow::showUnsavedChanges(Editor *e)
{
    if (!e || e->filePath.isEmpty())
        return;

    const QFileInfo fi(e->filePath);
    if (!fi.exists() || !fi.isReadable()) {
        messageBox(QMessageBox::Warning, TR("Unsaved Changes"),
                   TR("File \u201c%1\u201d no longer exists or cannot be read.").arg(fi.fileName()),
                   {TR("OK")}, 0, 0);
        return;
    }

    // Bandingkan mtime untuk menghindari membaca disk jika file belum berubah
    // sejak terakhir kali diketahui oleh editor.
    if (fi.lastModified() == e->knownMtime) {
        messageBox(QMessageBox::Information, TR("Unsaved Changes"),
                   TR("File \u201c%1\u201d has no changes on disk.").arg(fi.fileName()),
                   {TR("OK")}, 0, 0);
        return;
    }

    // loadFile() hanya membaca isi disk untuk perbandingan; isi editor
    // tidak pernah ditimpa oleh fungsi ini.
    const LoadResult saved = loadFile(e->filePath);
    if (!saved.ok) {
        messageBox(QMessageBox::Warning, TR("Could not open \u201c%1\u201d").arg(QFileInfo(e->filePath).fileName()),
                   saved.error, {TR("OK")}, 0, 0);
        return;
    }

    static const QRegularExpression eol(QStringLiteral("\r\n|\r|\n"));
    const QStringList a = saved.text.split(eol); // what is on disk
    const QStringList b = e->documentText().split(eol); // what is in the editor

    struct Op
    {
        char kind; // ' ' unchanged, '-' only on disk, '+' only in the editor
        int a;
        int b;
    };
    QList<Op> ops;

    int pre = 0;
    while (pre < a.size() && pre < b.size() && a.at(pre) == b.at(pre))
        ++pre;
    int suf = 0;
    while (suf < a.size() - pre && suf < b.size() - pre && a.at(a.size() - 1 - suf) == b.at(b.size() - 1 - suf))
        ++suf;
    const int n = a.size() - pre - suf;
    const int m = b.size() - pre - suf;

    for (int i = 0; i < pre; ++i)
        ops.append({' ', i, i});

    if (qint64(n) * m <= 4000000) {
        // longest common subsequence of the changed middle part
        QList<int> lcs(qsizetype(n + 1) * (m + 1), 0);
        const auto at = [&lcs, m](int i, int j) -> int & { return lcs[qsizetype(i) * (m + 1) + j]; };
        for (int i = n - 1; i >= 0; --i) {
            for (int j = m - 1; j >= 0; --j) {
                at(i, j) = a.at(pre + i) == b.at(pre + j) ? at(i + 1, j + 1) + 1 : qMax(at(i + 1, j), at(i, j + 1));
            }
        }
        int i = 0;
        int j = 0;
        while (i < n && j < m) {
            if (a.at(pre + i) == b.at(pre + j)) {
                ops.append({' ', pre + i, pre + j});
                ++i;
                ++j;
            } else if (at(i + 1, j) >= at(i, j + 1)) {
                ops.append({'-', pre + i, -1});
                ++i;
            } else {
                ops.append({'+', -1, pre + j});
                ++j;
            }
        }
        for (; i < n; ++i)
            ops.append({'-', pre + i, -1});
        for (; j < m; ++j)
            ops.append({'+', -1, pre + j});
    } else {
        // too large to align line by line: show the middle as one removed + one added block
        for (int i = 0; i < n; ++i)
            ops.append({'-', pre + i, -1});
        for (int j = 0; j < m; ++j)
            ops.append({'+', -1, pre + j});
    }

    for (int k = 0; k < suf; ++k)
        ops.append({' ', (int)(a.size() - suf + k), (int)(b.size() - suf + k)});

    // line numbers of every op, then mark the ops worth showing (changes + 3 lines of context)
    constexpr int kContext = 3;
    QList<int> aNo(ops.size());
    QList<int> bNo(ops.size());
    QList<bool> show(ops.size(), false);
    bool anyChange = false;
    int ai = 0;
    int bi = 0;
    for (int k = 0; k < ops.size(); ++k) {
        aNo[k] = ai;
        bNo[k] = bi;
        if (ops.at(k).kind != '+')
            ++ai;
        if (ops.at(k).kind != '-')
            ++bi;
        if (ops.at(k).kind != ' ') {
            anyChange = true;
            for (int d = qMax(0, k - kContext); d <= qMin(int(ops.size()) - 1, k + kContext); ++d)
                show[d] = true;
        }
    }

    QDialog dlg(this);
    dlg.setWindowTitle(TR("Unsaved Changes") + QStringLiteral(" — ") + displayName(e));
    dlg.setPalette(m_theme.toPalette());
    dlg.resize(820, 560);

    auto *layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto *view = new QPlainTextEdit(&dlg);
    view->setReadOnly(true);
    view->setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont f(m_fontFamily, m_fontSize);
    f.setStyleHint(QFont::Monospace);
    view->setFont(f);
    view->setFrameShape(QFrame::NoFrame);
    view->setStyleSheet(QStringLiteral("QPlainTextEdit { background-color: %1; color: %2; }")
                            .arg(m_theme.editorBackground.name(QColor::HexRgb), m_theme.editorForeground.name(QColor::HexRgb)));
    layout->addWidget(view, 1);

    QColor removedBg = m_theme.error;
    removedBg.setAlpha(m_theme.isDark ? 60 : 45);
    QColor addedBg = m_theme.synString;
    addedBg.setAlpha(m_theme.isDark ? 55 : 40);

    QTextCursor cur(view->document());
    bool firstLine = true;
    const auto addLine = [&](const QString &text, const QColor &bg, const QColor &fg) {
        if (!firstLine)
            cur.insertBlock();
        firstLine = false;
        QTextBlockFormat bf;
        if (bg.isValid())
            bf.setBackground(bg);
        cur.setBlockFormat(bf);
        QTextCharFormat cf;
        cf.setForeground(fg);
        cur.insertText(text, cf);
    };

    if (!anyChange) {
        addLine(TR("No changes."), QColor(), m_theme.onSurfaceVariant);
    } else {
        bool inHunk = false;
        for (int k = 0; k < ops.size(); ++k) {
            if (!show.at(k)) {
                inHunk = false;
                continue;
            }
            if (!inHunk) {
                addLine(QStringLiteral("@@ -%1 +%2 @@").arg(aNo.at(k) + 1).arg(bNo.at(k) + 1), QColor(),
                        m_theme.onSurfaceVariant);
                inHunk = true;
            }
            const Op &op = ops.at(k);
            if (op.kind == '-')
                addLine(QStringLiteral("- ") + a.at(op.a), removedBg, m_theme.editorForeground);
            else if (op.kind == '+')
                addLine(QStringLiteral("+ ") + b.at(op.b), addedBg, m_theme.editorForeground);
            else
                addLine(QStringLiteral("  ") + a.at(op.a), QColor(), m_theme.onSurfaceVariant);
        }
    }

    auto *row = new QHBoxLayout;
    row->addStretch(1);
    auto *ok = new QPushButton(TR("OK"), &dlg);
    ok->setDefault(true);
    connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    row->addWidget(ok);
    layout->addLayout(row);

    dlg.exec();
}




void MainWindow::showEditorContextMenu(Editor *e, const QPoint &globalPos)
{
    if (!e)
        return;

    const bool hasFile = !e->filePath.isEmpty();
    const bool hasSelection = e->textCursor().hasSelection();
    const bool canDiff = hasFile && e->document()->isModified() && QFileInfo::exists(e->filePath);

    const auto label = [](const QString &text, const QKeySequence &ks) {
        return ks.isEmpty() ? text : text + QLatin1Char('	') + ks.toString(QKeySequence::NativeText);
    };

    // Like Sublime Text, cut and copy work on the whole line when nothing is selected.
    const auto lineToClipboard = [](Editor *ed, bool remove) {
        QTextCursor c = ed->textCursor();
        c.movePosition(QTextCursor::StartOfBlock);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        const QString text = c.selectedText();
        if (!c.atEnd())
            c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor); // take the line break too
        QGuiApplication::clipboard()->setText(text + QLatin1Char('\n'));
        if (remove)
            c.removeSelectedText();
    };

    QMenu menu(this);

    QAction *diff = menu.addAction(TR("Show Unsaved Changes…"));
    diff->setEnabled(canDiff);
    connect(diff, &QAction::triggered, this, [this, e] { showUnsavedChanges(e); });

    menu.addSeparator();

    QAction *cut = menu.addAction(label(TR("Cut"), QKeySequence(QKeySequence::Cut)));
    connect(cut, &QAction::triggered, this, [e, hasSelection, lineToClipboard] {
        if (hasSelection)
            e->cut();
        else
            lineToClipboard(e, true);
        e->setFocus();
    });

    QAction *copy = menu.addAction(label(TR("Copy"), QKeySequence(QKeySequence::Copy)));
    connect(copy, &QAction::triggered, this, [e, hasSelection, lineToClipboard] {
        if (hasSelection)
            e->copy();
        else
            lineToClipboard(e, false);
        e->setFocus();
    });

    QAction *paste = menu.addAction(label(TR("Paste"), QKeySequence(QKeySequence::Paste)));
    paste->setEnabled(e->canPaste());
    connect(paste, &QAction::triggered, this, [e] {
        e->paste();
        e->setFocus();
    });

    menu.addSeparator();

    QAction *selectAll = menu.addAction(label(TR("Select All"), QKeySequence(QKeySequence::SelectAll)));
    connect(selectAll, &QAction::triggered, this, [e] {
        e->selectAll();
        e->setFocus();
    });

    menu.addSeparator();

    QAction *openFolder = menu.addAction(TR("Open Containing Folder…"));
    openFolder->setEnabled(hasFile);
    connect(openFolder, &QAction::triggered, this, [e] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(e->filePath).absolutePath()));
    });

    QAction *copyPath = menu.addAction(TR("Copy File Path"));
    copyPath->setEnabled(hasFile);
    connect(copyPath, &QAction::triggered, this, [e] { QGuiApplication::clipboard()->setText(e->filePath); });

    QAction *reveal = menu.addAction(TR("Reveal in Side Bar"));
    reveal->setEnabled(hasFile);
    connect(reveal, &QAction::triggered, this, [this, e] {
        if (!m_projectSidebar)
            return;
        if (!m_projectSidebar->isVisible())
            toggleProjectSidebar();
        m_projectSidebar->setRootPath(QFileInfo(e->filePath).absolutePath());
    });

    menu.exec(globalPos);
}


void MainWindow::applyTheme()
{
    m_theme = themeManager().theme();

    // Widgets that bNote does not paint itself (labels, combo boxes, the editor viewport,
    // scroll bars, menus) take their colours from the palette and the style sheet. Feed
    // both from the theme so the whole window uses one set of colours, whatever palette
    // the desktop style is using.
    setPalette(m_theme.toPalette());
    setStyleSheet(styleSheetFor(m_theme));

    const QColor iconColor = m_theme.onSurfaceVariant;
    for (QAction *a : m_actions) {
        const QString n = a->property("iconName").toString();
        if (!n.isEmpty())
            a->setIcon(Icons::make(n, iconColor));
    }
    m_titleBar->setColors(m_theme.titleBarForeground, m_theme.onSurfaceVariant);

    // Apply theme to all editors
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(i));
        if (e)
            e->applyTheme(m_theme);
    }

    // Apply theme to other widgets
    m_findBar->applyTheme(m_theme);
    m_buildBar->applyTheme(m_theme);
    m_status->applyTheme(m_theme);
    m_projectSidebar->applyTheme(m_theme);
    m_minimap->applyTheme(m_theme);
    m_commandPalette->applyTheme(m_theme);
    m_gotoAnything->applyTheme(m_theme);
    m_findInFilesPanel->applyTheme(m_theme);
    m_buildPanel->applyTheme(m_theme);
    m_preferencesDialog->applyTheme(m_theme);

    // Update window icon colors for window controls
    if (m_titleBar)
        m_titleBar->updateWindowControls();

    update();
}

void MainWindow::applyEditorSettings(Editor *e)
{
    e->applyTheme(m_theme);
    e->setShowLineNumbers(m_lineNumbers);
    e->setHighlightCurrentLine(m_highlightLine);
    e->setWrap(m_wordWrap);
    e->setInsertSpaces(m_insertSpaces);
    e->setAutoIndent(m_autoIndent);
    QFont f(m_fontFamily, m_fontSize);
    f.setStyleHint(QFont::Monospace);
    e->setFont(f);
    e->setTabWidth(m_tabWidth);
}

void MainWindow::applyFont()
{
    QFont f(m_fontFamily, m_fontSize);
    f.setStyleHint(QFont::Monospace);
    for (int i = 0; i < tabCount(); ++i)
        editorAt(i)->setFont(f);
    updateStatus();
}

void MainWindow::changeZoom(int delta)
{
    m_fontSize = qBound(6, m_fontSize + delta, 48);
    applyFont();
}

int MainWindow::zoomPercent() const
{
    return qRound(100.0 * m_fontSize / kDefaultFontSize);
}

void MainWindow::chooseFont()
{
    bool ok = false;
    const QFont f = QFontDialog::getFont(&ok, QFont(m_fontFamily, m_fontSize), this, TR("Editor Font"),
                                         QFontDialog::MonospacedFonts);
    if (!ok)
        return;
    m_fontFamily = f.family();
    m_fontSize = qBound(6, f.pointSize() > 0 ? f.pointSize() : m_fontSize, 48);
    applyFont();
}

// ===========================================================================
// documents
// ===========================================================================

int MainWindow::tabCount() const
{
    return m_tabWidget ? m_tabWidget->count() : 0;
}

Editor *MainWindow::editorAt(int index) const
{
    if (!m_tabWidget || index < 0 || index >= m_tabWidget->count())
        return nullptr;
    return qobject_cast<Editor *>(m_tabWidget->widget(index));
}

Editor *MainWindow::current() const
{
    if (!m_tabWidget)
        return nullptr;
    return qobject_cast<Editor *>(m_tabWidget->currentWidget());
}

Editor *MainWindow::createEditor()
{
    auto *editor = new Editor;
    applyEditorSettings(editor);
    
    // Connect editor signals
    connect(editor, &QPlainTextEdit::cursorPositionChanged, this, [this, editor] { if (editor == current()) updateStatus(); });
    connect(editor, &QPlainTextEdit::selectionChanged, this, [this, editor] {
        if (editor == current()) {
            updateStatus();
            updateActionStates();
        }
    });
    connect(editor, &QPlainTextEdit::undoAvailable, this, [this, editor](bool b) { if (editor == current()) m_actUndo->setEnabled(b); });
    connect(editor, &QPlainTextEdit::redoAvailable, this, [this, editor](bool b) { if (editor == current()) m_actRedo->setEnabled(b); });
    connect(editor->document(), &QTextDocument::modificationChanged, this, [this, editor](bool) {
        updateTabTitle(editor);
        if (editor == current())
            updateTitle();
    });
    connect(editor, &QPlainTextEdit::textChanged, this, [this, editor] {
        if (editor == current() && m_findBar->isVisible())
            m_infoTimer.start();
    });
    connect(editor, &Editor::zoomRequested, this, [this](int d) { changeZoom(d); });
    connect(editor, &Editor::filesDropped, this, &MainWindow::openFiles);

    // Sublime-style right-click menu instead of Qt's standard one.
    editor->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(editor, &QWidget::customContextMenuRequested, this, [this, editor](const QPoint &pos) {
        // QAbstractScrollArea reports the position in viewport coordinates.
        showEditorContextMenu(editor, editor->viewport()->mapToGlobal(pos));
    });

    // Add to tab widget
    editor->untitledIndex = ++m_untitledCounter;
    const QString name = TR("Untitled %1").arg(editor->untitledIndex);
    const int idx = m_tabWidget->addTab(editor, name);
    m_tabWidget->setTabToolTip(idx, name);
    m_tabWidget->setCurrentIndex(idx);

    // Emit editorCreated signal for features that need it
    emit editorCreated(editor);

    return editor;
}

void MainWindow::addEditorTab(Editor *e)
{
    // Editor is already added to tab widget by createEditor()
    Q_UNUSED(e);
}

void MainWindow::updateTabBarVisibility()
{
    if (m_tabWidget)
        m_tabWidget->setVisible(tabCount() > 0);
}

void MainWindow::newTab()
{
    createEditor();
}

void MainWindow::openFiles(const QStringList &paths)
{
    for (const QString &p : paths) {
        if (!p.isEmpty())
            openFile(p);
    }
    if (tabCount() == 0)
        newTab();
}

bool MainWindow::openFile(const QString &path)
{
    const QFileInfo info(path);
    QString canon = info.canonicalFilePath();
    if (canon.isEmpty())
        canon = info.absoluteFilePath();

    // Check if already open
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(i));
        if (e && e->filePath == canon) {
            m_tabWidget->setCurrentIndex(i);
            return true;
        }
    }

    Editor *target = nullptr;
    Editor *cur = current();
    if (cur && tabCount() == 1 && cur->filePath.isEmpty() && !cur->document()->isModified() && cur->document()->isEmpty())
        target = cur;
    const bool created = (target == nullptr);
    if (created)
        target = createEditor();

    if (info.exists()) {
        if (info.isDir()) {
            if (created)
                delete target;
            return false;
        }
        if (!loadInto(target, canon)) {
            if (created)
                delete target;
            return false;
        }
    } else {
        // Like gedit: a path that does not exist yet opens an empty document that will create it on save.
        target->filePath = canon;
        target->setSyntax(syntaxFromFileName(canon));
        target->document()->setModified(false);
    }

    updateTabTitle(target);
    updateTitle();
    updateStatus();
    return true;
}

bool MainWindow::loadInto(Editor *e, const QString &path)
{
    const LoadResult r = loadFile(path);
    if (!r.ok) {
        messageBox(QMessageBox::Warning, TR("Could not open \u201c%1\u201d").arg(QFileInfo(path).fileName()), r.error,
                   {TR("OK")}, 0, 0);
        return false;
    }
    e->setPlainText(r.text);
    e->document()->setModified(false);
    e->document()->clearUndoRedoStacks();
    e->filePath = path;
    e->encoding = r.encoding;
    e->lineEnding = r.lineEnding;
    e->knownMtime = QFileInfo(path).lastModified();

    Syntax s = syntaxFromFileName(path);
    if (s == Syntax::Plain)
        s = syntaxFromFirstLine(e->document()->firstBlock().text());
    e->setSyntax(s);

    QTextCursor c(e->document());
    e->setTextCursor(c);
    if (!m_watcher.files().contains(path))
        m_watcher.addPath(path);
    addRecent(path);
    return true;
}

int MainWindow::messageBox(QMessageBox::Icon icon, const QString &text, const QString &info,
                           const QStringList &buttons, int defaultIndex, int cancelIndex)
{
    QMessageBox box(icon, QStringLiteral("bNote"), text, QMessageBox::NoButton, this);
    box.setInformativeText(info);
    QList<QPushButton *> btns;
    for (int i = 0; i < buttons.size(); ++i) {
        QMessageBox::ButtonRole role = QMessageBox::ActionRole;
        if (i == cancelIndex)
            role = QMessageBox::RejectRole;
        else if (i == defaultIndex)
            role = QMessageBox::AcceptRole;
        btns << box.addButton(buttons.at(i), role);
    }
    if (defaultIndex >= 0)
        box.setDefaultButton(btns.at(defaultIndex));
    if (cancelIndex >= 0)
        box.setEscapeButton(btns.at(cancelIndex));
    box.exec();
    const int idx = btns.indexOf(qobject_cast<QPushButton *>(box.clickedButton()));
    if (idx >= 0)
        return idx;
    return cancelIndex >= 0 ? cancelIndex : 0;
}

bool MainWindow::maybeSave(Editor *e)
{
    if (!e->document()->isModified())
        return true;
    // Activate the tab containing this editor
    int idx = m_tabWidget->indexOf(e);
    if (idx >= 0)
        m_tabWidget->setCurrentIndex(idx);
    const int choice = messageBox(QMessageBox::Warning,
                                  TR("Save changes to \u201c%1\u201d before closing?").arg(displayName(e)),
                                  TR("Your changes will be lost if you don't save them."),
                                  {TR("Save"), TR("Don't Save"), TR("Cancel")}, 0, 2);
    if (choice == 0)
        return saveEditor(e, false);
    return choice == 1;
}

bool MainWindow::saveEditor(Editor *e, bool saveAs)
{
    QString path = e->filePath;
    if (path.isEmpty() || saveAs) {
        const QString suggested = path.isEmpty() ? QDir(startDir()).filePath(displayName(e) + QStringLiteral(".txt")) : path;
        path = QFileDialog::getSaveFileName(this, TR("Save As"), suggested, TR("All Files") + QStringLiteral(" (*)"));
        if (path.isEmpty())
            return false;
    }

    const SaveResult r = saveFile(path, e->documentText(), e->encoding, e->lineEnding);
    if (!r.ok) {
        messageBox(QMessageBox::Warning, TR("Could not save \u201c%1\u201d").arg(QFileInfo(path).fileName()), r.error,
                   {TR("OK")}, 0, 0);
        return false;
    }
    if (r.encodingFallback) {
        e->encoding = r.usedEncoding;
        messageBox(QMessageBox::Information, TR("Some characters cannot be stored in the selected encoding."),
                   TR("The file was saved as UTF-8 instead."), {TR("OK")}, 0, 0);
    }

    QString canon = QFileInfo(path).canonicalFilePath();
    if (canon.isEmpty())
        canon = path;
    const QString old = e->filePath;
    if (!old.isEmpty() && old != canon)
        m_watcher.removePath(old);
    e->filePath = canon;
    e->knownMtime = QFileInfo(canon).lastModified();
    m_watcher.removePath(canon); // atomic saves replace the inode; start watching the new one
    m_watcher.addPath(canon);
    e->document()->setModified(false);

    if (old != canon) {
        const Syntax s = syntaxFromFileName(canon);
        if (s != Syntax::Plain)
            e->setSyntax(s);
    }
    m_lastDir = QFileInfo(canon).absolutePath();
    addRecent(canon);
    updateTabTitle(e);
    if (e == current()) {
        updateTitle();
        updateStatus();
    }
    return true;
}

bool MainWindow::saveAll()
{
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(i));
        if (e && e->document()->isModified() && !saveEditor(e, false))
            return false;
    }
    return true;
}

void MainWindow::closeTab(int index)
{
    if (index < 0 || index >= tabCount())
        return;
    closeEditor(editorAt(index));
}

bool MainWindow::closeEditor(Editor *e)
{
    if (!maybeSave(e))
        return false;

    int totalEditors = m_tabWidget->count();

    if (totalEditors == 1) {
        e->document()->setModified(false); // decision already made; do not ask again in closeEvent
        close();
        return true;
    }

    int idx = m_tabWidget->indexOf(e);
    if (idx >= 0) {
        const QString path = e->filePath;
        m_tabWidget->removeTab(idx);

        if (!path.isEmpty()) {
            m_watcher.removePath(path);
            m_pendingExternal.remove(path);
        }
        e->deleteLater();
        return true;
    }
    return true;
}

void MainWindow::closeOtherTabs(Editor *keep)
{
    QList<Editor *> others;
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(i));
        if (e && e != keep)
            others << e;
    }
    for (Editor *e : others) {
        if (!closeEditor(e))
            return;
    }
}

QString MainWindow::displayName(const Editor *e) const
{
    if (e->filePath.isEmpty())
        return TR("Untitled %1").arg(e->untitledIndex);
    return QFileInfo(e->filePath).fileName();
}

void MainWindow::updateTabTitle(Editor *e)
{
    int idx = m_tabWidget->indexOf(e);
    if (idx >= 0) {
        QString name = displayName(e);
        name.replace(QLatin1Char('&'), QStringLiteral("&&"));
        if (e->document()->isModified())
            name.prepend(QStringLiteral("\u25CF "));
        m_tabWidget->setTabText(idx, name);
        m_tabWidget->setTabToolTip(idx, e->filePath.isEmpty() ? displayName(e) : e->filePath);
    }
}

QString MainWindow::prettyDir(const QString &path) const
{
    const QString home = QDir::homePath();
    if (path == home)
        return QStringLiteral("~");
    if (path.startsWith(home + QLatin1Char('/')))
        return QStringLiteral("~") + path.mid(home.size());
    return path;
}

QString MainWindow::startDir() const
{
    if (Editor *e = current(); e && !e->filePath.isEmpty())
        return QFileInfo(e->filePath).absolutePath();
    if (!m_lastDir.isEmpty() && QDir(m_lastDir).exists())
        return m_lastDir;
    return QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
}

void MainWindow::updateTitle()
{
    Editor *e = current();
    if (!e) {
        m_titleBar->setTitle(QStringLiteral("bNote"), QString(), QString());
        setWindowTitle(QStringLiteral("bNote"));
        return;
    }
    const QString name = displayName(e);
    const bool mod = e->document()->isModified();
    const QString sub = e->filePath.isEmpty() ? QString() : prettyDir(QFileInfo(e->filePath).absolutePath());
    m_titleBar->setTitle((mod ? QStringLiteral("\u25CF ") : QString()) + name, sub,
                         e->filePath.isEmpty() ? name : e->filePath);
    setWindowTitle((mod ? QStringLiteral("*") : QString()) + name + QStringLiteral(" \u2014 bNote"));
}

void MainWindow::updateStatus()
{
    Editor *e = current();
    if (!e)
        return;
    const QTextCursor c = e->textCursor();
    m_status->setPosition(e->currentLine(), e->currentColumn(), c.selectionEnd() - c.selectionStart());
    m_status->setSyntax(syntaxName(e->syntax()));
    m_status->setTabInfo(m_insertSpaces ? TR("Spaces: %1").arg(m_tabWidth) : TR("Tab Size: %1").arg(m_tabWidth));
    m_status->setLineEnding(lineEndingName(e->lineEnding));
    m_status->setEncoding(encodingName(e->encoding));
    m_status->setZoom(zoomPercent());
}

void MainWindow::updateActionStates()
{
    Editor *e = current();
    if (!e)
        return;
    const bool sel = e->textCursor().hasSelection();
    m_actUndo->setEnabled(e->document()->isUndoAvailable());
    m_actRedo->setEnabled(e->document()->isRedoAvailable());
    m_actCut->setEnabled(sel);
    m_actCopy->setEnabled(sel);

    // Sync checkable action state with actual editor/window state
    m_actWrap->setChecked(m_wordWrap);
    m_actLineNumbers->setChecked(m_lineNumbers);
    m_actHighlightLine->setChecked(m_highlightLine);
    m_actInsertSpaces->setChecked(m_insertSpaces);
    m_actAutoIndent->setChecked(m_autoIndent);
    if (m_minimap)
        m_actToggleMinimap->setChecked(m_minimap->isVisible());
    if (m_projectSidebar)
        m_actToggleProjectSidebar->setChecked(m_projectSidebar->isVisible());
    if (m_bottomPanel)
        m_actToggleBottomPanel->setChecked(m_bottomPanel->isVisible());
}

// ===========================================================================
// files changed on disk
// ===========================================================================

void MainWindow::onFileChanged(const QString &path)
{
    m_pendingExternal.insert(path);
    QTimer::singleShot(250, this, [this] {
        if (isActiveWindow())
            processExternalChanges();
    });
}

void MainWindow::processExternalChanges()
{
    const QSet<QString> paths = m_pendingExternal;
    m_pendingExternal.clear();
    for (const QString &p : paths) {
        Editor *e = nullptr;
        // Search in all tabs
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            Editor *ed = qobject_cast<Editor *>(m_tabWidget->widget(i));
            if (ed && ed->filePath == p) {
                e = ed;
                break;
            }
        }
        if (!e)
            continue;
        const QFileInfo fi(p);
        if (!fi.exists())
            continue; // deleted: keep the buffer so the user can save it again
        if (!m_watcher.files().contains(p))
            m_watcher.addPath(p);
        if (fi.lastModified() == e->knownMtime)
            continue;

        // Activate the tab containing this editor
        int idx = m_tabWidget->indexOf(e);
        if (idx >= 0)
            m_tabWidget->setCurrentIndex(idx);

        const bool modified = e->document()->isModified();
        const int choice = messageBox(QMessageBox::Question,
                                      TR("\u201c%1\u201d was changed by another program.").arg(displayName(e)),
                                      modified ? TR("Reloading will discard your unsaved changes.")
                                               : TR("Do you want to reload it?"),
                                      {TR("Reload"), TR("Keep Current")}, 0, 1);
        if (choice == 0) {
            reloadEditor(e);
        } else {
            e->knownMtime = fi.lastModified();
            e->document()->setModified(true);
        }
    }
}

void MainWindow::reloadEditor(Editor *e)
{
    const int pos = e->textCursor().position();
    const int scroll = e->verticalScrollBar()->value();
    if (!loadInto(e, e->filePath))
        return;
    QTextCursor c(e->document());
    c.setPosition(qMin(pos, e->document()->characterCount() - 1));
    e->setTextCursor(c);
    e->verticalScrollBar()->setValue(scroll);
}

// ===========================================================================
// search
// ===========================================================================

void MainWindow::showFind(bool replace)
{
    Editor *e = current();
    if (!e)
        return;
    QString seed;
    const QTextCursor c = e->textCursor();
    if (c.hasSelection()) {
        const QString sel = c.selectedText();
        if (!sel.contains(QChar::ParagraphSeparator) && sel.size() < 200)
            seed = sel;
    }
    m_findBar->show();
    if (replace)
        m_findBar->setReplaceVisible(true);
    m_findBar->focusFind(seed);
    onSearchChanged();
}

void MainWindow::hideFind()
{
    m_findBar->hide();
    // Clear search highlight from all editors
    for (int i = 0; i < m_tabWidget->count(); ++i) {
        Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(i));
        if (e)
            e->setSearchHighlight(SearchOptions());
    }
    if (Editor *e = current())
        e->setFocus();
}

void MainWindow::onSearchChanged()
{
    Editor *e = current();
    if (!e)
        return;
    const SearchOptions o = m_findBar->options();
    e->setSearchHighlight(o);
    if (!o.text.isEmpty() && o.expression().isValid()) {
        QTextCursor c = e->textCursor();
        c.setPosition(c.selectionStart());
        e->setTextCursor(c);
        e->find(o, false, true);
    }
    updateMatchInfo();
}

void MainWindow::doFind(bool backward)
{
    Editor *e = current();
    if (!e)
        return;
    e->find(m_findBar->options(), backward, true);
    updateMatchInfo();
}

void MainWindow::updateMatchInfo()
{
    Editor *e = current();
    if (!e)
        return;
    const SearchOptions o = m_findBar->options();
    const bool invalid = !o.text.isEmpty() && !o.expression().isValid();
    int index = 0;
    int total = 0;
    if (!invalid)
        e->searchStats(o, index, total);
    m_findBar->setMatchInfo(index, total, invalid);
}

// ===========================================================================
// panel visibility
// ===========================================================================

void MainWindow::toggleProjectSidebar()
{
    if (!m_projectSidebar)
        return;

    if (m_projectSidebar->isVisible()) {
        // Remember the width while the sidebar still has one; once hidden it reports 0.
        m_sidebarWidth = m_projectSidebar->width();
        m_projectSidebar->setVisible(false);
        return;
    }

    m_projectSidebar->setVisible(true);
    QList<int> sizes = m_hSplitter->sizes();
    if (sizes.size() >= 2) {
        const int w = m_sidebarWidth > 0 ? m_sidebarWidth : 250;
        const int delta = w - sizes[0];
        sizes[0] = w;
        sizes[1] = qMax(100, sizes[1] - delta);
        m_hSplitter->setSizes(sizes);
    }
}

void MainWindow::toggleBottomPanel()
{
    if (!m_bottomPanel)
        return;
    bool visible = !m_bottomPanel->isVisible();
    m_bottomPanel->setVisible(visible);
    // Bottom panel is now a simple widget in the main layout
    // No splitter to manage sizes
}

void MainWindow::toggleFindInFilesPanel()
{
    if (!m_bottomPanel || !m_findInFilesPanel)
        return;
    if (!m_bottomPanel->isVisible()) {
        toggleBottomPanel();
    }
    m_bottomPanel->setCurrentWidget(m_findInFilesPanel);
    m_findInFilesPanel->setFocus();
    // Set project root and open files
    if (m_findInFilesPanel)
        m_findInFilesPanel->setProjectRoot(startDir());
}

void MainWindow::toggleOutputPanel()
{
    if (!m_bottomPanel || !m_buildPanel)
        return;
    if (!m_bottomPanel->isVisible()) {
        toggleBottomPanel();
    }
    m_bottomPanel->setCurrentWidget(m_buildPanel);
}

void MainWindow::showBuildBar()
{
    if (!m_buildBar)
        return;
    m_buildBar->show();
    if (m_bottomPanel && !m_bottomPanel->isVisible())
        toggleBottomPanel();
    if (m_bottomPanel)
        m_bottomPanel->setCurrentWidget(m_buildPanel);
}

void MainWindow::hideBuildBar()
{
    if (m_buildBar)
        m_buildBar->hide();
}

// ===========================================================================
// misc
// ===========================================================================

void MainWindow::addRecent(const QString &path)
{
    m_recent.removeAll(path);
    m_recent.prepend(path);
    while (m_recent.size() > kMaxRecent)
        m_recent.removeLast();
    QSettings().setValue(QStringLiteral("recent"), m_recent);
    rebuildRecentMenu();
}

void MainWindow::rebuildRecentMenu()
{
    if (!m_recentMenu)
        return;
    m_recentMenu->clear();
    for (const QString &p : std::as_const(m_recent)) {
        const QFileInfo fi(p);
        QAction *a = m_recentMenu->addAction(fi.fileName() + QStringLiteral("   \u2014   ") + prettyDir(fi.absolutePath()));
        connect(a, &QAction::triggered, this, [this, p] { openFile(p); });
    }
    if (!m_recent.isEmpty()) {
        m_recentMenu->addSeparator();
        m_recentMenu->addAction(m_actClearRecent);
    }
    m_recentMenu->setEnabled(!m_recent.isEmpty());
}

void MainWindow::goToLine()
{
    Editor *e = current();
    if (!e)
        return;
    QInputDialog dlg(this);
    dlg.setWindowTitle(TR("Go to Line"));
    dlg.setLabelText(TR("Line number:"));
    dlg.setInputMode(QInputDialog::IntInput);
    dlg.setIntRange(1, e->blockCount());
    dlg.setIntValue(e->currentLine());
    dlg.setOkButtonText(TR("OK"));
    dlg.setCancelButtonText(TR("Cancel"));
    if (dlg.exec() == QDialog::Accepted) {
        e->goToLine(dlg.intValue());
        e->setFocus();
    }
}

void MainWindow::printCurrent()
{
    Editor *e = current();
    if (!e)
        return;
    QPrinter printer;
    QPrintDialog dlg(&printer, this);
    dlg.setWindowTitle(TR("Print"));
    if (dlg.exec() != QDialog::Accepted)
        return;
    // Print from a plain copy so colours from the on-screen theme never reach the paper.
    QTextDocument doc;
    QFont f(m_fontFamily, 10);
    f.setStyleHint(QFont::Monospace);
    doc.setDefaultFont(f);
    doc.setPlainText(e->documentText());
    doc.print(&printer);
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, TR("About bNote"),
                       QStringLiteral("<h3>bNote %1</h3><p>%2</p><p>\u00A9 2026 PT Merdekasoft Teknologi Indonesia</p>")
                           .arg(QStringLiteral(BNOTE_VERSION), TR("A simple, fast text editor for B-OS.")));
}

// ===========================================================================
// frameless window behaviour
// ===========================================================================

void MainWindow::toggleMaximize()
{
    if (isMaximized())
        showNormal();
    else
        showMaximized();
}

Qt::Edges MainWindow::edgesAt(const QPoint &local) const
{
    Qt::Edges e;
    if (local.x() < kResizeMargin)
        e |= Qt::LeftEdge;
    if (local.x() >= width() - kResizeMargin)
        e |= Qt::RightEdge;
    if (local.y() < kResizeMargin)
        e |= Qt::TopEdge;
    if (local.y() >= height() - kResizeMargin)
        e |= Qt::BottomEdge;
    return e;
}

void MainWindow::updateResizeCursor(Qt::Edges edges)
{
    if (!edges) {
        if (m_resizeCursorActive) {
            QGuiApplication::restoreOverrideCursor();
            m_resizeCursorActive = false;
        }
        return;
    }
    Qt::CursorShape shape = Qt::SizeHorCursor;
    const bool h = edges & (Qt::LeftEdge | Qt::RightEdge);
    const bool v = edges & (Qt::TopEdge | Qt::BottomEdge);
    if (h && v)
        shape = ((edges & Qt::LeftEdge) && (edges & Qt::TopEdge)) || ((edges & Qt::RightEdge) && (edges & Qt::BottomEdge))
                    ? Qt::SizeFDiagCursor
                    : Qt::SizeBDiagCursor;
    else if (v)
        shape = Qt::SizeVerCursor;

    if (!m_resizeCursorActive) {
        QGuiApplication::setOverrideCursor(shape);
        m_resizeCursorActive = true;
    } else if (shape != m_resizeCursorShape) {
        QGuiApplication::changeOverrideCursor(shape);
    }
    m_resizeCursorShape = shape;
}

bool MainWindow::eventFilter(QObject *obj, QEvent *ev)
{
    auto *w = qobject_cast<QWidget *>(obj);
    if (!w || w->window() != this)
        return QWidget::eventFilter(obj, ev);

    // Middle click closes a tab; double click on empty tab-bar space opens a new one.
    if (obj == m_tabWidget->tabBar()) {
        if (ev->type() == QEvent::MouseButtonRelease) {
            auto *me = static_cast<QMouseEvent *>(ev);
            if (me->button() == Qt::MiddleButton) {
                const int i = m_tabWidget->tabBar()->tabAt(me->position().toPoint());
                if (i >= 0) {
                    closeTab(i);
                    return true;
                }
            }
        } else if (ev->type() == QEvent::MouseButtonDblClick) {
            auto *me = static_cast<QMouseEvent *>(ev);
            if (me->button() == Qt::LeftButton && m_tabWidget->tabBar()->tabAt(me->position().toPoint()) < 0) {
                newTab();
                return true;
            }
        }
    }

    switch (ev->type()) {
    case QEvent::MouseMove:
    case QEvent::MouseButtonPress: {
        auto *me = static_cast<QMouseEvent *>(ev);
        if (isMaximized() || isFullScreen()) {
            updateResizeCursor(Qt::Edges());
            break;
        }
        const Qt::Edges edges = edgesAt(mapFromGlobal(me->globalPosition().toPoint()));
        if (ev->type() == QEvent::MouseMove) {
            if (!(me->buttons() & Qt::LeftButton))
                updateResizeCursor(edges);
        } else if (edges && me->button() == Qt::LeftButton) {
            if (QWindow *wh = windowHandle())
                wh->startSystemResize(edges);
            return true;
        }

        break;
    }
    case QEvent::Leave:
        if (obj == this)
            updateResizeCursor(Qt::Edges());
        break;
    default:
        break;
    }
    return QWidget::eventFilter(obj, ev);
}

void MainWindow::changeEvent(QEvent *e)
{
    QWidget::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange && m_titleBar) {
        const bool max = isMaximized() || isFullScreen();
        if (layout()) {
            const int m = max ? 0 : kWindowMargin;
            layout()->setContentsMargins(m, m, m, m);
        }
        update();
    } else if (e->type() == QEvent::ActivationChange && isActiveWindow() && !m_pendingExternal.isEmpty()) {
        QTimer::singleShot(0, this, [this] { processExternalChanges(); });
    }
}

void MainWindow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (isMaximized() || isFullScreen()) {
        p.fillRect(rect(), m_theme.background);
        return;
    }

    // Empat sudut membulat seperti hive-qt. Tepi 1 px diisi sebagai pita antara
    // path luar dan path dalam, supaya tebalnya rata di sisi lurus maupun busur
    // (pen stroke pada busur jadi setengah transparan dan tampak berundak).
    // Digambar langsung, bukan lewat cache pixmap, agar ikut device pixel ratio
    // (skala pecahan Wayland) dan tidak memakai bingkai lama saat jendela dipindah
    // ke layar dengan skala berbeda.
    auto rounded = [](const QRectF &box, qreal r) {
        QPainterPath path;
        path.addRoundedRect(box, r, r);
        return path;
    };
    const QRectF frame = QRectF(rect()).adjusted(kWindowMargin, kWindowMargin,
                                                  -kWindowMargin, -kWindowMargin);
    p.fillPath(rounded(frame, kWindowRadius), m_theme.windowBorder);
    p.fillPath(rounded(frame.adjusted(1, 1, -1, -1), kWindowRadius - 1), m_theme.background);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    const bool silent = property("closeSilently").toBool(); // used by automated tests only
    // Check all editors
    for (int i = 0; i < m_tabWidget->count() && !silent; ++i) {
        Editor *ed = qobject_cast<Editor *>(m_tabWidget->widget(i));
        if (ed && ed->document()->isModified() && !maybeSave(ed)) {
            e->ignore();
            return;
        }
    }
    saveSettings();
    saveSession();
    e->accept();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls())
        e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *e)
{
    QStringList files;
    for (const QUrl &u : e->mimeData()->urls()) {
        if (u.isLocalFile())
            files << u.toLocalFile();
    }
    if (!files.isEmpty()) {
        e->acceptProposedAction();
        openFiles(files);
    }
}

// ===========================================================================
// new feature setup
// ===========================================================================

void MainWindow::setupCommandPalette()
{
    m_commandPalette = new CommandPalette(this);
    // Add actions to command palette
    QList<QAction *> allActions = m_actions;
    if (Editor *e = current()) {
        for (QAction *a : e->actions()) {
            allActions.append(a);
        }
    }
    m_commandPalette->setCommands(allActions);
    connect(m_commandPalette, &CommandPalette::commandActivated, this, [this](QAction *a) {
        a->trigger();
    });
}

void MainWindow::setupGotoAnything()
{
    m_gotoAnything = new GotoAnything(this);
    connect(m_gotoAnything, &GotoAnything::fileSelected, this, [this](const QString &path, int line, int column) {
        openFile(path);
        if (Editor *e = current()) {
            if (line > 0)
                e->goToLine(line);
        }
    });
    connect(m_gotoAnything, &GotoAnything::symbolSelected, this, [this](const QString &path, int line, int column) {
        if (Editor *e = current()) {
            // Find symbol in current editor
            SearchOptions opts;
            opts.text = path;
            opts.matchCase = true;
            if (e->find(opts, false, true)) {
                e->setFocus();
            }
        }
    });
}

void MainWindow::setupProjectSidebar()
{
    // m_projectSidebar is created in createUi()
    // It's already connected to openFile signal
}

void MainWindow::setupFindInFiles()
{
    // m_findInFilesPanel is created in createUi()
    // Connect to editor changes to update open files list
    connect(m_tabWidget, &QTabWidget::currentChanged, this, [this](int) {
        if (m_findInFilesPanel) {
            QStringList openFiles;
            for (int i = 0; i < m_tabWidget->count(); ++i) {
                Editor *ed = qobject_cast<Editor *>(m_tabWidget->widget(i));
                if (ed && !ed->filePath.isEmpty())
                    openFiles << ed->filePath;
            }
            m_findInFilesPanel->setOpenFiles(openFiles);
        }
    });
}

void MainWindow::setupMinimap()
{
    // m_minimap is created in createUi()
    m_minimap->setVisible(m_minimapVisible);
    m_minimap->setMinimumWidth(120);
    m_minimap->setMaximumWidth(200);
}

void MainWindow::setupBookmarks()
{
    m_bookmarkManager = new BookmarkManager(this);
    // Navigation is handled via actions (Next/Prev Bookmark)
    // The BookmarkManager doesn't emit activation signals
}

void MainWindow::setupSplitView()
{
    // Split view actions are disabled in Sublime-style layout
    // Connect to no-ops (already connected in createActions)
}

void MainWindow::setupSnippets()
{
    m_snippetManager = new SnippetManager(this);
    // SnippetManager doesn't need per-editor attachment
    // It works with QTextCursor directly
}

void MainWindow::setupMacros()
{
    m_macroRecorder = new MacroRecorder(this);
    m_macroPlayer = new MacroPlayer(this);
    // MacroRecorder and MacroPlayer work with QTextCursor directly
    // No per-editor connection needed
}

void MainWindow::setupBuildSystem()
{
    // m_buildPanel is created in createUi() as part of bottom panel
    // m_buildBar is created in createUi()
    // Connect to editor changes to update build context
    connect(m_tabWidget, &QTabWidget::currentChanged, this, [this](int) {
        if (m_buildPanel) {
            Editor *e = current();
            if (e && !e->filePath.isEmpty()) {
                m_buildPanel->setProjectRoot(QFileInfo(e->filePath).absolutePath());
                m_buildPanel->setCurrentFile(e->filePath, syntaxName(e->syntax()));
            }
        }
    });
}

void MainWindow::setupPreferences()
{
    m_preferencesDialog = new PreferencesDialog(this);
    connect(m_preferencesDialog, &PreferencesDialog::settingsChanged, this, [this] {
        // Apply settings to all editors
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(i));
            if (e)
                applyEditorSettings(e);
        }
    });
}

void MainWindow::setupSessionManager()
{
    m_sessionManager = new SessionManager(this);
    // SessionManager uses saveSession/restoreSession methods, not signals
    // Session is saved in closeEvent and restored in restoreSession()
}

void MainWindow::restoreSession()
{
    if (!m_sessionManager)
        return;

    QList<EditorState> editors;
    int currentIndex = 0;
    if (!m_sessionManager->restoreSession(editors, currentIndex) || editors.isEmpty())
        return;

    // createUi() already made one empty "Untitled" tab; the first restored document takes it over.
    Editor *placeholder = current();
    auto isFreshPlaceholder = [this, placeholder] {
        return placeholder && tabCount() == 1 && placeholder->filePath.isEmpty()
               && !placeholder->document()->isModified() && placeholder->document()->isEmpty();
    };

    for (const EditorState &st : std::as_const(editors)) {
        Editor *e = nullptr;
        bool fromSession = false; // true when the text comes from the session, not from disk

        if (!st.filePath.isEmpty() && QFileInfo::exists(st.filePath)) {
            if (!openFile(st.filePath))
                continue;
            e = current();
            if (e && st.modified && e->documentText() != st.text) {
                e->setPlainText(st.text);
                e->document()->setModified(true);
                fromSession = true;
            }
        } else {
            if (st.filePath.isEmpty() && st.text.isEmpty())
                continue; // an empty untitled tab is not worth bringing back
            e = isFreshPlaceholder() ? placeholder : createEditor();
            e->setPlainText(st.text);
            e->filePath = st.filePath; // stays empty for untitled documents
            e->document()->setModified(true);
            if (st.filePath.isEmpty() && st.untitledIndex > 0) {
                e->untitledIndex = st.untitledIndex;
                m_untitledCounter = qMax(m_untitledCounter, st.untitledIndex);
            }
            fromSession = true;
        }
        if (!e)
            continue;

        if (fromSession) {
            e->encoding = st.encoding;
            e->lineEnding = st.lineEnding;
            e->setSyntax(st.syntax);
        }

        const int last = qMax(0, e->document()->characterCount() - 1);
        QTextCursor c(e->document());
        c.setPosition(qMin(st.anchorPosition, last));
        c.setPosition(qMin(st.cursorPosition, last), QTextCursor::KeepAnchor);
        e->setTextCursor(c);

        // The scroll range only exists after the first layout pass.
        const int v = st.scrollValue;
        const int h = st.hScrollValue;
        QTimer::singleShot(0, e, [e, v, h] {
            e->verticalScrollBar()->setValue(v);
            e->horizontalScrollBar()->setValue(h);
        });
        updateTabTitle(e);
    }

    // Drop the leftover empty tab if something else was restored next to it.
    if (placeholder && placeholder->filePath.isEmpty()
        && !placeholder->document()->isModified() && placeholder->document()->isEmpty() && tabCount() > 1)
        closeEditor(placeholder);

    if (currentIndex >= 0 && currentIndex < tabCount())
        m_tabWidget->setCurrentIndex(currentIndex);
    if (Editor *e = current())
        e->setFocus();
}

void MainWindow::saveSession()
{
    if (m_sessionManager) {
        QList<EditorState> editors;
        for (int i = 0; i < m_tabWidget->count(); ++i) {
            Editor *e = qobject_cast<Editor *>(m_tabWidget->widget(i));
            if (e) {
                EditorState state;
                state.filePath = e->filePath;
                state.untitledIndex = e->untitledIndex;
                state.modified = e->document()->isModified();
                state.text = e->documentText();
                state.cursorPosition = e->textCursor().position();
                state.anchorPosition = e->textCursor().anchor();
                state.scrollValue = e->verticalScrollBar()->value();
                state.hScrollValue = e->horizontalScrollBar()->value();
                state.encoding = e->encoding;
                state.lineEnding = e->lineEnding;
                state.syntax = e->syntax();
                editors.append(state);
            }
        }
        int currentIndex = m_tabWidget->currentIndex();
        m_sessionManager->saveSession(editors, currentIndex);
    }
}

void MainWindow::saveProject()
{
    QString path = QFileDialog::getSaveFileName(this, TR("Save Project"), startDir(),
                                                TR("bNote Project") + QStringLiteral(" (*.bnoteproj)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QStringLiteral(".bnoteproj"), Qt::CaseInsensitive))
        path += QStringLiteral(".bnoteproj");

    QJsonObject project;
    project[QStringLiteral("version")] = 1;

    // Root folder
    QString root = m_projectSidebar ? m_projectSidebar->rootPath() : QString();
    project[QStringLiteral("root")] = root;

    // Open files
    QJsonArray filesArr;
    for (int i = 0; i < tabCount(); ++i) {
        Editor *e = editorAt(i);
        if (!e || e->filePath.isEmpty())
            continue;
        QJsonObject fobj;
        fobj[QStringLiteral("path")] = e->filePath;
        fobj[QStringLiteral("line")] = e->currentLine();
        fobj[QStringLiteral("column")] = e->currentColumn();
        fobj[QStringLiteral("syntax")] = int(e->syntax());
        fobj[QStringLiteral("encoding")] = int(e->encoding);
        fobj[QStringLiteral("lineEnding")] = int(e->lineEnding);
        fobj[QStringLiteral("modified")] = e->document()->isModified();
        filesArr.append(fobj);
    }
    project[QStringLiteral("files")] = filesArr;

    // UI state
    project[QStringLiteral("sidebarVisible")] = m_projectSidebar ? m_projectSidebar->isVisible() : false;
    project[QStringLiteral("sidebarWidth")] = m_projectSidebar ? m_projectSidebar->width() : 250;
    project[QStringLiteral("bottomPanelVisible")] = m_bottomPanel ? m_bottomPanel->isVisible() : false;
    project[QStringLiteral("buildBarVisible")] = m_buildBar ? m_buildBar->isVisible() : false;
    project[QStringLiteral("geometry")] = QString(saveGeometry().toBase64());

    QJsonDocument doc(project);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        messageBox(QMessageBox::Warning, TR("Could not save project"),
                   TR("Could not open \u201c%1\u201d for writing.").arg(QFileInfo(path).fileName()),
                   {TR("OK")}, 0, 0);
        return;
    }
    f.write(doc.toJson(QJsonDocument::Indented));
    f.close();
}

bool MainWindow::loadProject(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        messageBox(QMessageBox::Warning, TR("Could not open project"),
                   TR("Could not open \u201c%1\u201d for reading.").arg(QFileInfo(path).fileName()),
                   {TR("OK")}, 0, 0);
        return false;
    }
    QByteArray data = f.readAll();
    f.close();

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull() || !doc.isObject()) {
        messageBox(QMessageBox::Warning, TR("Invalid project file"),
                   TR("File \u201c%1\u201d is not a valid bNote project.").arg(QFileInfo(path).fileName()),
                   {TR("OK")}, 0, 0);
        return false;
    }

    QJsonObject project = doc.object();
    int version = project[QStringLiteral("version")].toInt(1);
    Q_UNUSED(version);

    // Root folder
    QString root = project[QStringLiteral("root")].toString();
    if (!root.isEmpty() && m_projectSidebar) {
        m_projectSidebar->setRootPath(root);
    }

    // Close current tabs except the first empty one
    while (tabCount() > 1) {
        closeEditor(editorAt(tabCount() - 1));
    }

    // Open files
    QJsonArray filesArr = project[QStringLiteral("files")].toArray();
    for (const QJsonValue &v : filesArr) {
        QJsonObject fobj = v.toObject();
        QString fpath = fobj[QStringLiteral("path")].toString();
        if (!fpath.isEmpty())
            openFile(fpath);
    }

    // Apply cursor positions to opened files (after they are loaded)
    for (const QJsonValue &v : filesArr) {
        QJsonObject fobj = v.toObject();
        QString fpath = fobj[QStringLiteral("path")].toString();
        if (fpath.isEmpty())
            continue;
        for (int i = 0; i < tabCount(); ++i) {
            Editor *e = editorAt(i);
            if (e && e->filePath == fpath) {
                int line = fobj[QStringLiteral("line")].toInt(1);
                e->goToLine(qBound(1, line, e->blockCount()));
                break;
            }
        }
    }

    // UI state
    if (project.contains(QStringLiteral("sidebarVisible")) && m_projectSidebar)
        m_projectSidebar->setVisible(project[QStringLiteral("sidebarVisible")].toBool());
    if (project.contains(QStringLiteral("sidebarWidth")) && m_projectSidebar)
        m_sidebarWidth = project[QStringLiteral("sidebarWidth")].toInt(250);
    if (project.contains(QStringLiteral("bottomPanelVisible")) && m_bottomPanel)
        m_bottomPanel->setVisible(project[QStringLiteral("bottomPanelVisible")].toBool());
    if (project.contains(QStringLiteral("buildBarVisible")) && m_buildBar)
        m_buildBar->setVisible(project[QStringLiteral("buildBarVisible")].toBool());
    if (project.contains(QStringLiteral("geometry"))) {
        QByteArray geom = QByteArray::fromBase64(project[QStringLiteral("geometry")].toString().toUtf8());
        restoreGeometry(geom);
    }

    // Sinkronkan state checkable action dengan visibilitas panel setelah load project
    if (m_actToggleProjectSidebar)
        m_actToggleProjectSidebar->setChecked(m_projectSidebar ? m_projectSidebar->isVisible() : false);
    if (m_actToggleBottomPanel)
        m_actToggleBottomPanel->setChecked(m_bottomPanel ? m_bottomPanel->isVisible() : false);
    if (m_actToggleMinimap)
        m_actToggleMinimap->setChecked(m_minimap ? m_minimap->isVisible() : false);

    return true;
}

void MainWindow::switchProject(const QString &path)
{
    if (!loadProject(path))
        return;
    addRecent(path);
}

void MainWindow::showKeyBindingsDialog()
{
    QDialog dlg(this);
    dlg.setWindowTitle(TR("Key Bindings"));
    dlg.resize(700, 500);
    auto *layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(12, 12, 12, 12);

    auto *table = new QTableWidget(&dlg);
    table->setColumnCount(2);
    table->setHorizontalHeaderLabels({TR("Action"), TR("Shortcut")});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);

    QMap<int, QAction *> rowToAction;
    int row = 0;
    for (QAction *a : std::as_const(m_actions)) {
        table->insertRow(row);
        QString text = a->text();
        int tab = text.indexOf(QLatin1Char('\t'));
        if (tab >= 0)
            text = text.left(tab);
        auto *item0 = new QTableWidgetItem(text);
        item0->setFlags(item0->flags() & ~Qt::ItemIsEditable);
        table->setItem(row, 0, item0);

        QKeySequence sc = a->shortcut();
        QString scStr = sc.isEmpty() ? QStringLiteral("(none)") : sc.toString(QKeySequence::NativeText);
        auto *item1 = new QTableWidgetItem(scStr);
        item1->setData(Qt::UserRole, a->property("trKey").toByteArray());
        table->setItem(row, 1, item1);

        rowToAction[row] = a;
        row++;
    }
    layout->addWidget(table);

    auto *btnEdit = new QPushButton(TR("Change Shortcut"), &dlg);
    auto *btnReset = new QPushButton(TR("Reset to Default"), &dlg);
    auto *btnBox = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dlg);

    auto *btnLayout = new QHBoxLayout;
    btnLayout->addWidget(btnEdit);
    btnLayout->addWidget(btnReset);
    btnLayout->addStretch();
    layout->addLayout(btnLayout);
    layout->addWidget(btnBox);

    QAction *selectedAction = nullptr;

    auto updateSelection = [&]() {
        auto items = table->selectedItems();
        if (items.isEmpty()) {
            selectedAction = nullptr;
            btnEdit->setEnabled(false);
            btnReset->setEnabled(false);
            return;
        }
        int r = items.first()->row();
        selectedAction = rowToAction.value(r);
        btnEdit->setEnabled(selectedAction != nullptr);
        btnReset->setEnabled(selectedAction != nullptr && !selectedAction->shortcut().isEmpty());
    };

    connect(table, &QTableWidget::itemSelectionChanged, this, updateSelection);
    updateSelection();

    connect(btnEdit, &QPushButton::clicked, this, [this, &dlg, &table, &selectedAction, &updateSelection, &rowToAction]() {
        if (!selectedAction)
            return;
        QKeySequence oldSc = selectedAction->shortcut();
        QKeySequenceEdit edit(oldSc, &dlg);
        QDialog capDlg(&dlg);
        capDlg.setWindowTitle(TR("Enter Key Sequence"));
        auto *capLayout = new QVBoxLayout(&capDlg);
        capLayout->addWidget(new QLabel(TR("Press the desired key combination for %1:").arg(selectedAction->text()), &capDlg));
        capLayout->addWidget(&edit);
        auto *capBtns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &capDlg);
        capLayout->addWidget(capBtns);
        connect(capBtns, &QDialogButtonBox::accepted, &capDlg, &QDialog::accept);
        connect(capBtns, &QDialogButtonBox::rejected, &capDlg, &QDialog::reject);
        edit.setFocus();

        if (capDlg.exec() == QDialog::Accepted) {
            QKeySequence newSc = edit.keySequence();
            if (!newSc.isEmpty()) {
                // Conflict check
                QString conflictWith;
                for (QAction *a : std::as_const(m_actions)) {
                    if (a != selectedAction && a->shortcut() == newSc) {
                        conflictWith = a->text();
                        break;
                    }
                }
                if (!conflictWith.isEmpty()) {
                    messageBox(QMessageBox::Warning, TR("Shortcut Conflict"),
                               TR("Shortcut \u201c%1\u201d is already used by \u201c%2\u201d.")
                                   .arg(newSc.toString(QKeySequence::NativeText), conflictWith),
                               {TR("OK")}, 0, 0);
                    return;
                }
                selectedAction->setShortcut(newSc);
                int r = -1;
                for (int i = 0; i < table->rowCount(); ++i) {
                    if (rowToAction.value(i) == selectedAction) {
                        r = i;
                        break;
                    }
                }
                if (r >= 0) {
                    auto *item = table->item(r, 1);
                    item->setText(newSc.isEmpty() ? QStringLiteral("(none)") : newSc.toString(QKeySequence::NativeText));
                }
            }
        }
        updateSelection();
    });

    connect(btnReset, &QPushButton::clicked, this, [this, &table, &selectedAction, &rowToAction, &updateSelection]() {
        if (!selectedAction)
            return;
        selectedAction->setShortcut(QKeySequence());
        int r = -1;
        for (int i = 0; i < table->rowCount(); ++i) {
            if (rowToAction.value(i) == selectedAction) {
                r = i;
                break;
            }
        }
        if (r >= 0) {
            auto *item = table->item(r, 1);
            item->setText(QStringLiteral("(none)"));
        }
        updateSelection();
    });

    connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() == QDialog::Accepted) {
        saveShortcuts();
    }
}

void MainWindow::loadShortcuts()
{
    QSettings s;
    s.beginGroup(QStringLiteral("Shortcuts"));
    for (QAction *a : std::as_const(m_actions)) {
        QByteArray key = a->property("trKey").toByteArray();
        if (key.isEmpty())
            continue;
        QString saved = s.value(QString::fromLatin1(key)).toString();
        if (!saved.isEmpty()) {
            QKeySequence sc(saved);
            if (!sc.isEmpty())
                a->setShortcut(sc);
        }
    }
    s.endGroup();
}

void MainWindow::saveShortcuts()
{
    QSettings s;
    s.beginGroup(QStringLiteral("Shortcuts"));
    for (QAction *a : std::as_const(m_actions)) {
        QByteArray key = a->property("trKey").toByteArray();
        if (key.isEmpty())
            continue;
        QKeySequence sc = a->shortcut();
        s.setValue(QString::fromLatin1(key), sc.isEmpty() ? QString() : sc.toString(QKeySequence::PortableText));
    }
    s.endGroup();
}

void MainWindow::showThemeColorSchemeDialog()
{
    QDialog dlg(this);
    dlg.setWindowTitle(TR("Theme / Color Scheme"));
    dlg.resize(400, 300);
    auto *layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(12, 12, 12, 12);

    layout->addWidget(new QLabel(TR("Select a theme:"), &dlg));

    auto *combo = new QComboBox(&dlg);
    combo->addItem(TR("System"), QVariant::fromValue(static_cast<int>(2)));
    combo->addItem(TR("Dark"), QVariant::fromValue(static_cast<int>(0)));
    combo->addItem(TR("Light"), QVariant::fromValue(static_cast<int>(1)));
    combo->setCurrentIndex(static_cast<int>(themeManager().mode()));
    layout->addWidget(combo);

    auto *btnResetTheme = new QPushButton(TR("Reset ke Default"), &dlg);
    connect(btnResetTheme, &QPushButton::clicked, this, [combo, this] {
        combo->setCurrentIndex(static_cast<int>(ThemeManager::Mode::System));
        themeManager().setMode(ThemeManager::Mode::System);
        applyTheme();
    });
    layout->addWidget(btnResetTheme);

    auto *btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(btnBox);

    if (dlg.exec() == QDialog::Accepted) {
        int modeIdx = combo->currentData().toInt();
        ThemeManager::Mode newMode = static_cast<ThemeManager::Mode>(modeIdx);
        if (newMode != themeManager().mode()) {
            themeManager().setMode(newMode);
            applyTheme();
        }
    }
}

void MainWindow::showShortcutsDialog()
{
    QDialog dlg(this);
    dlg.setWindowTitle(TR("Shortcuts"));
    dlg.resize(700, 500);
    auto *layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(12, 12, 12, 12);

    auto *table = new QTableWidget(&dlg);
    table->setColumnCount(2);
    table->setHorizontalHeaderLabels({TR("Action"), TR("Shortcut")});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);

    int row = 0;
    for (QAction *a : std::as_const(m_actions)) {
        if (a->text().isEmpty())
            continue;
        table->insertRow(row);
        QString text = a->text();
        int tab = text.indexOf(QLatin1Char('\t'));
        if (tab >= 0)
            text = text.left(tab);
        auto *item0 = new QTableWidgetItem(text);
        item0->setFlags(item0->flags() & ~Qt::ItemIsEditable);
        table->setItem(row, 0, item0);

        QKeySequence sc = a->shortcut();
        QString scStr = sc.isEmpty() ? QStringLiteral("(none)") : sc.toString(QKeySequence::NativeText);
        auto *item1 = new QTableWidgetItem(scStr);
        item1->setFlags(item1->flags() & ~Qt::ItemIsEditable);
        table->setItem(row, 1, item1);
        row++;
    }
    layout->addWidget(table);

    auto *btnBox = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    layout->addWidget(btnBox);

    dlg.exec();
}

void MainWindow::showDiagnosticsDialog()
{
    QDialog dlg(this);
    dlg.setWindowTitle(TR("Diagnostics"));
    dlg.resize(500, 400);
    auto *layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(12, 12, 12, 12);

    auto *text = new QPlainTextEdit(&dlg);
    text->setReadOnly(true);
    QString info;
    info += QStringLiteral("bNote %1\n").arg(QStringLiteral(BNOTE_VERSION));
    info += QStringLiteral("Qt %1 (%2)\n").arg(qVersion()).arg(QT_VERSION_STR);
    info += QStringLiteral("Build: %1 %2\n").arg(__DATE__).arg(__TIME__);
    info += QStringLiteral("Compiler: %1\n").arg(__GNUC__ ? QStringLiteral("GCC %1.%2.%3").arg(__GNUC__).arg(__GNUC_MINOR__).arg(__GNUC_PATCHLEVEL__) : QStringLiteral("unknown"));
    info += QStringLiteral("Architecture: %1\n").arg(QSysInfo::currentCpuArchitecture());
    info += QStringLiteral("OS: %1 %2\n").arg(QSysInfo::prettyProductName()).arg(QSysInfo::kernelVersion());
    info += QStringLiteral("Theme mode: %1\n").arg(static_cast<int>(themeManager().mode()));
    info += QStringLiteral("Theme dark: %1\n").arg(m_theme.isDark ? TR("ya") : TR("tidak"));
    info += QStringLiteral("Language: %1\n").arg(Tr::nativeName(m_lang));
    text->setPlainText(info);
    layout->addWidget(text);

    auto *btnBox = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    layout->addWidget(btnBox);

    dlg.exec();
}
