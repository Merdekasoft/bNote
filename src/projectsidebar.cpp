#include "projectsidebar.h"
#include "theme.h"
#include "thememanager.h"

#include "translator.h"
#include "icons.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileSystemWatcher>
#include <QHeaderView>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

ProjectSidebar::ProjectSidebar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("ProjectSidebar"));
    setupUi();
    applyTheme(themeManager().theme());
}

ProjectSidebar::~ProjectSidebar() = default;

void ProjectSidebar::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // Toolbar
    auto *toolbar = new QToolBar(this);
    toolbar->setIconSize(QSize(16, 16));
    toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    toolbar->setMovable(false);

    auto *openFolder = toolbar->addAction(Icons::make(QStringLiteral("open"), palette().color(QPalette::Text)), TR("Open Folder"));
    openFolder->setProperty("iconName", QStringLiteral("open"));
    connect(openFolder, &QAction::triggered, this, [this] {
        QString dir = QFileDialog::getExistingDirectory(this, TR("Open Folder"), m_rootPath.isEmpty() ? QDir::homePath() : m_rootPath);
        if (!dir.isEmpty())
            setRootPath(dir);
    });

    auto *refreshAct = toolbar->addAction(Icons::make(QStringLiteral("chevron-down"), palette().color(QPalette::Text)), TR("Refresh"));
    refreshAct->setProperty("iconName", QStringLiteral("chevron-down"));
    connect(refreshAct, &QAction::triggered, this, &ProjectSidebar::refresh);

    m_filter = new QLineEdit(toolbar);
    m_filter->setPlaceholderText(TR("Filter files..."));
    m_filter->setClearButtonEnabled(true);
    m_filter->setMaximumWidth(200);
    toolbar->addWidget(m_filter);

    auto *spacer = new QWidget(toolbar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);

    m_closeBtn = new QToolButton(toolbar);
    m_closeBtn->setText(QLatin1String("×"));
    m_closeBtn->setToolTip(TR("Close Project Sidebar"));
    m_closeBtn->setFocusPolicy(Qt::NoFocus);
    m_closeBtn->setAutoRaise(true);
    connect(m_closeBtn, &QToolButton::clicked, this, &ProjectSidebar::closeRequested);
    toolbar->addWidget(m_closeBtn);

    layout->addWidget(toolbar);

    // Tree view
    m_model = new QFileSystemModel(this);
    m_model->setReadOnly(true);
    m_model->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
    m_model->setNameFilterDisables(false);

    m_nameFilters << QStringLiteral("*.cpp") << QStringLiteral("*.h") << QStringLiteral("*.hpp")
                  << QStringLiteral("*.py") << QStringLiteral("*.js") << QStringLiteral("*.ts")
                  << QStringLiteral("*.json") << QStringLiteral("*.md") << QStringLiteral("*.txt")
                  << QStringLiteral("*.html") << QStringLiteral("*.css") << QStringLiteral("*.xml")
                  << QStringLiteral("*.yaml") << QStringLiteral("*.yml") << QStringLiteral("*.toml")
                  << QStringLiteral("*.ini") << QStringLiteral("*.conf") << QStringLiteral("*.sh")
                  << QStringLiteral("*.sql") << QStringLiteral("*.java") << QStringLiteral("*.cs")
                  << QStringLiteral("*.go") << QStringLiteral("*.rs") << QStringLiteral("*.php");
    m_model->setNameFilters(m_nameFilters);

    m_tree = new QTreeView(this);
    m_tree->setModel(m_model);
    m_tree->setRootIsDecorated(true);
    m_tree->setItemsExpandable(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setAnimated(false);
    m_tree->setHeaderHidden(true);
    m_tree->setExpandsOnDoubleClick(false);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);

    // Hide all columns except name
    for (int i = 1; i < m_model->columnCount(); ++i)
        m_tree->hideColumn(i);

    m_tree->setIndentation(16);
    m_tree->setIconSize(QSize(16, 16));

    connect(m_tree, &QTreeView::doubleClicked, this, [this](const QModelIndex &idx) {
        if (!idx.isValid())
            return;
        QString path = m_model->filePath(idx);
        QFileInfo info(path);
        if (info.isFile()) {
            emit fileOpened(path);
        } else if (info.isDir()) {
            m_tree->setExpanded(idx, !m_tree->isExpanded(idx));
        }
    });

    connect(m_tree, &QTreeView::customContextMenuRequested, this, [this](const QPoint &pos) {
        QModelIndex idx = m_tree->indexAt(pos);
        if (idx.isValid()) {
            m_tree->setCurrentIndex(idx);
            setupContextMenu();
            m_contextMenu->exec(m_tree->viewport()->mapToGlobal(pos));
        }
    });

    connect(m_filter, &QLineEdit::textChanged, this, [this](const QString &text) {
        m_model->setNameFilters(text.isEmpty() ? m_nameFilters : QStringList(text + QStringLiteral("*")));
    });

    layout->addWidget(m_tree, 1);
}

void ProjectSidebar::setupContextMenu()
{
    if (m_contextMenu)
        m_contextMenu->deleteLater();

    m_contextMenu = new QMenu(this);
    QModelIndex idx = m_tree->currentIndex();
    if (!idx.isValid())
        return;

    QString path = m_model->filePath(idx);
    QFileInfo info(path);
    bool isDir = info.isDir();

    if (isDir) {
        auto *openInTerminal = m_contextMenu->addAction(TR("Open in Terminal"));
        connect(openInTerminal, &QAction::triggered, this, [path] {
            // Platform-specific terminal opening would go here
        });
    }

    auto *newFile = m_contextMenu->addAction(TR("New File"));
    connect(newFile, &QAction::triggered, this, [this, path, info] {
        QString dir = info.isDir() ? path : QFileInfo(path).absolutePath();
        QString name = QInputDialog::getText(this, TR("New File"), TR("File name:"));
        if (!name.isEmpty()) {
            QFile f(QDir(dir).filePath(name));
            if (f.open(QIODevice::WriteOnly))
                f.close();
            refresh();
        }
    });

    if (isDir) {
        auto *newFolder = m_contextMenu->addAction(TR("New Folder"));
        connect(newFolder, &QAction::triggered, this, [this, path] {
            QString name = QInputDialog::getText(this, TR("New Folder"), TR("Folder name:"));
            if (!name.isEmpty()) {
                QDir(path).mkdir(name);
                refresh();
            }
        });
    }

    m_contextMenu->addSeparator();

    auto *rename = m_contextMenu->addAction(TR("Rename"));
    connect(rename, &QAction::triggered, this, [this, path, info] {
        QString newName = QInputDialog::getText(this, TR("Rename"), TR("New name:"), QLineEdit::Normal, info.fileName());
        if (!newName.isEmpty() && newName != info.fileName()) {
            QFile::rename(path, QDir(info.absolutePath()).filePath(newName));
            refresh();
        }
    });

    auto *del = m_contextMenu->addAction(TR("Delete"));
    connect(del, &QAction::triggered, this, [this, path, info] {
        if (QMessageBox::question(this, TR("Delete"), TR("Delete \u201c%1\u201d?").arg(info.fileName()),
                                  QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
            if (info.isDir())
                QDir(path).removeRecursively();
            else
                QFile::remove(path);
            refresh();
        }
    });

    m_contextMenu->addSeparator();

    auto *copyPath = m_contextMenu->addAction(TR("Copy Path"));
    connect(copyPath, &QAction::triggered, this, [path] {
        QGuiApplication::clipboard()->setText(path);
    });

    auto *reveal = m_contextMenu->addAction(TR("Reveal in File Manager"));
    connect(reveal, &QAction::triggered, this, [path] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
    });
}

void ProjectSidebar::setRootPath(const QString &path)
{
    m_rootPath = path;
    m_model->setRootPath(path);
    m_tree->setRootIndex(m_model->index(path));
    setWindowTitle(QFileInfo(path).fileName());
}

QString ProjectSidebar::rootPath() const
{
    return m_rootPath;
}

void ProjectSidebar::refresh()
{
    QString currentRoot = m_rootPath;
    m_model->setRootPath(QString());
    m_model->setRootPath(currentRoot);
    m_tree->setRootIndex(m_model->index(currentRoot));
}

void ProjectSidebar::contextMenuEvent(QContextMenuEvent *e)
{
    QModelIndex idx = m_tree->indexAt(e->pos());
    if (idx.isValid()) {
        m_tree->setCurrentIndex(idx);
        setupContextMenu();
        m_contextMenu->exec(e->globalPos());
    } else {
        // Empty area context menu
        QMenu menu(this);
        auto *newFile = menu.addAction(TR("New File"));
        connect(newFile, &QAction::triggered, this, [this] {
            QString name = QInputDialog::getText(this, TR("New File"), TR("File name:"));
            if (!name.isEmpty()) {
                QFile f(QDir(m_rootPath).filePath(name));
                if (f.open(QIODevice::WriteOnly))
                    f.close();
                refresh();
            }
        });
        auto *newFolder = menu.addAction(TR("New Folder"));
        connect(newFolder, &QAction::triggered, this, [this] {
            QString name = QInputDialog::getText(this, TR("New Folder"), TR("Folder name:"));
            if (!name.isEmpty()) {
                QDir(m_rootPath).mkdir(name);
                refresh();
            }
        });
        menu.addSeparator();
        auto *openFolder = menu.addAction(TR("Open Folder..."));
        connect(openFolder, &QAction::triggered, this, [this] {
            QString dir = QFileDialog::getExistingDirectory(this, TR("Open Folder"), m_rootPath);
            if (!dir.isEmpty())
                setRootPath(dir);
        });
        menu.exec(e->globalPos());
    }
}

void ProjectSidebar::applyTheme(const Theme &theme)
{
    setStyleSheet(theme.controlStyleSheet());

    const QColor iconColor = theme.sidebarForeground;
    for (QAction *act : findChildren<QAction *>()) {
        const QVariant iconProp = act->property("iconName");
        if (iconProp.isValid())
            act->setIcon(Icons::make(iconProp.toString(), iconColor));
    }
}
