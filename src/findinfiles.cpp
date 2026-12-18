#include "findinfiles.h"

#include "translator.h"
#include "icons.h"
#include "thememanager.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QProgressBar>
#include <QRegularExpression>
#include <QSettings>
#include <QThread>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

FindInFilesWorker::FindInFilesWorker(const Config &config)
    : m_config(config)
{
}

void FindInFilesWorker::start()
{
    m_cancelled = false;
    m_totalMatches = 0;
    m_filesWithMatches = 0;
    QStringList files = collectFiles();
    int total = files.size();
    int processed = 0;
    QElapsedTimer timer;
    timer.start();

    QRegularExpression re(m_config.searchText);
    if (!m_config.regex) {
        QString pattern = QRegularExpression::escape(m_config.searchText);
        if (m_config.wholeWord)
            pattern = QStringLiteral("\\b(?:") + pattern + QStringLiteral(")\\b");
        QRegularExpression::PatternOptions opts = QRegularExpression::UseUnicodePropertiesOption;
        if (!m_config.matchCase)
            opts |= QRegularExpression::CaseInsensitiveOption;
        re.setPattern(pattern);
        re.setPatternOptions(opts);
    } else {
        QRegularExpression::PatternOptions opts = QRegularExpression::UseUnicodePropertiesOption;
        if (!m_config.matchCase)
            opts |= QRegularExpression::CaseInsensitiveOption;
        re.setPatternOptions(opts);
    }

    if (!re.isValid()) {
        emit error(TR("Invalid regular expression"));
        return;
    }

    for (const QString &path : files) {
        {
            QMutexLocker locker(&m_mutex);
            if (m_cancelled)
                break;
        }

        searchFile(path);
        ++processed;
        if (processed % 10 == 0)
            emit progress(processed, total);
    }

    emit finished(m_totalMatches, m_filesWithMatches, timer.elapsed());
}

void FindInFilesWorker::cancel()
{
    QMutexLocker locker(&m_mutex);
    m_cancelled = true;
}

void FindInFilesWorker::searchFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;

    QRegularExpression re(m_config.searchText);
    if (!m_config.regex) {
        QString pattern = QRegularExpression::escape(m_config.searchText);
        if (m_config.wholeWord)
            pattern = QStringLiteral("\\b(?:") + pattern + QStringLiteral(")\\b");
        QRegularExpression::PatternOptions opts = QRegularExpression::UseUnicodePropertiesOption;
        if (!m_config.matchCase)
            opts |= QRegularExpression::CaseInsensitiveOption;
        re.setPattern(pattern);
        re.setPatternOptions(opts);
    } else {
        QRegularExpression::PatternOptions opts = QRegularExpression::UseUnicodePropertiesOption;
        if (!m_config.matchCase)
            opts |= QRegularExpression::CaseInsensitiveOption;
        re.setPatternOptions(opts);
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    int lineNum = 0;

    while (!stream.atEnd()) {
        {
            QMutexLocker locker(&m_mutex);
            if (m_cancelled)
                return;
        }

        QString line = stream.readLine();
        ++lineNum;

        QRegularExpressionMatchIterator it = re.globalMatch(line);
        bool fileHadMatch = false;

        while (it.hasNext()) {
            QRegularExpressionMatch match = it.next();
            if (match.capturedLength() == 0)
                continue;

            FindInFilesResult result;
            result.filePath = path;
            result.lineNumber = lineNum;
            result.column = match.capturedStart() + 1;
            result.lineText = line.trimmed();
            result.matchStart = match.capturedStart();
            result.matchLength = match.capturedLength();

            emit resultFound(result);
            ++m_totalMatches;
            fileHadMatch = true;
        }

        if (fileHadMatch)
            ++m_filesWithMatches;
    }
}

QStringList FindInFilesWorker::collectFiles() const
{
    QStringList files;

    if (m_config.searchOpenFilesOnly) {
        return m_config.openFilePaths;
    }

    QDir dir(m_config.rootPath);
    if (!dir.exists())
        return files;

    QDirIterator it(m_config.rootPath, m_config.filePatterns,
                    QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden,
                    QDirIterator::Subdirectories);

    while (it.hasNext()) {
        QString path = it.next();
        QFileInfo info(path);
        if (info.size() > 10 * 1024 * 1024) // Skip files > 10MB
            continue;
        files.append(path);
    }

    return files;
}

// ============================================================================

FindInFiles::FindInFiles(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("FindInFiles"));
    setupUi();
    applyTheme(themeManager().theme());
}

FindInFiles::~FindInFiles()
{
    if (m_worker) {
        m_worker->cancel();
        if (m_thread) {
            m_thread->quit();
            m_thread->wait(1000);
        }
    }
}

void FindInFiles::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    // Search row
    auto *searchRow = new QHBoxLayout;
    searchRow->setSpacing(4);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(TR("Find in files..."));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(200);
    searchRow->addWidget(m_search, 1);

    m_case = new QToolButton(this);
    m_case->setText(QStringLiteral("Aa"));
    m_case->setCheckable(true);
    m_case->setToolTip(TR("Match case"));
    searchRow->addWidget(m_case);

    m_word = new QToolButton(this);
    m_word->setText(QStringLiteral("ab"));
    m_word->setCheckable(true);
    m_word->setToolTip(TR("Whole word"));
    searchRow->addWidget(m_word);

    m_regex = new QToolButton(this);
    m_regex->setText(QStringLiteral(".*"));
    m_regex->setCheckable(true);
    m_regex->setToolTip(TR("Regular expression"));
    searchRow->addWidget(m_regex);

    m_searchBtn = new QToolButton(this);
    m_searchBtn->setIcon(Icons::make(QStringLiteral("search"), palette().color(QPalette::Text)));
    m_searchBtn->setToolTip(TR("Search"));
    searchRow->addWidget(m_searchBtn);

    m_cancelBtn = new QToolButton(this);
    m_cancelBtn->setIcon(Icons::make(QStringLiteral("close"), palette().color(QPalette::Text)));
    m_cancelBtn->setToolTip(TR("Cancel"));
    m_cancelBtn->setEnabled(false);
    searchRow->addWidget(m_cancelBtn);

    m_closeBtn = new QToolButton(this);
    m_closeBtn->setText(TR("Close"));
    m_closeBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_closeBtn->setToolTip(TR("Close Find in Files"));
    searchRow->addWidget(m_closeBtn);

    layout->addLayout(searchRow);

    // Options row
    auto *optionsRow = new QHBoxLayout;
    optionsRow->setSpacing(4);

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(TR("File pattern (e.g. *.cpp, *.h)"));
    m_filter->setMaximumWidth(200);
    optionsRow->addWidget(m_filter);

    auto *openFilesOnly = new QToolButton(this);
    openFilesOnly->setText(TR("Open files only"));
    openFilesOnly->setCheckable(true);
    openFilesOnly->setToolTip(TR("Search only in open files"));
    optionsRow->addWidget(openFilesOnly);

    optionsRow->addStretch();
    layout->addLayout(optionsRow);

    // Results tree
    m_results = new QTreeWidget(this);
    m_results->setHeaderLabels({TR("File"), TR("Line"), TR("Preview")});
    m_results->setRootIsDecorated(false);
    m_results->setAlternatingRowColors(true);
    m_results->setUniformRowHeights(true);
    m_results->setSelectionMode(QAbstractItemView::SingleSelection);
    m_results->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_results->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_results->header()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_results->setContextMenuPolicy(Qt::CustomContextMenu);
    layout->addWidget(m_results, 1);

    // Status bar
    auto *statusRow = new QHBoxLayout;
    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("MutedLabel"));
    m_progress = new QProgressBar(this);
    m_progress->setMaximumWidth(200);
    m_progress->setTextVisible(false);
    m_progress->hide();
    statusRow->addWidget(m_status);
    statusRow->addStretch();
    statusRow->addWidget(m_progress);
    layout->addLayout(statusRow);

    connect(m_search, &QLineEdit::returnPressed, this, &FindInFiles::startSearch);
    connect(m_searchBtn, &QToolButton::clicked, this, &FindInFiles::startSearch);
    connect(m_cancelBtn, &QToolButton::clicked, this, [this] {
        if (m_worker)
            m_worker->cancel();
    });
    connect(m_closeBtn, &QToolButton::clicked, this, &FindInFiles::closeRequested);
    connect(m_results, &QTreeWidget::itemActivated, this, &FindInFiles::onItemActivated);
    connect(m_results, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QTreeWidgetItem *item = m_results->itemAt(pos);
        if (!item)
            return;
        QMenu menu(this);
        auto *open = menu.addAction(TR("Open"));
        connect(open, &QAction::triggered, this, [this, item] { onItemActivated(item, 0); });
        auto *copy = menu.addAction(TR("Copy Path"));
        connect(copy, &QAction::triggered, this, [item] {
            QGuiApplication::clipboard()->setText(item->data(0, Qt::UserRole).toString());
        });
        menu.exec(m_results->viewport()->mapToGlobal(pos));
    });
}

void FindInFiles::setProjectRoot(const QString &path)
{
    m_projectRoot = path;
}

void FindInFiles::setOpenFiles(const QStringList &files)
{
    m_openFiles = files;
}

void FindInFiles::startSearch()
{
    QString text = m_search->text().trimmed();
    if (text.isEmpty())
        return;

    m_results->clear();
    m_status->setText(TR("Searching..."));
    m_progress->setRange(0, 0);
    m_progress->show();
    m_searchBtn->setEnabled(false);
    m_cancelBtn->setEnabled(true);

    FindInFilesWorker::Config config;
    config.searchText = text;
    config.rootPath = m_projectRoot;
    config.filePatterns = m_filter->text().split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (config.filePatterns.isEmpty())
        config.filePatterns << QStringLiteral("*");
    config.matchCase = m_case->isChecked();
    config.wholeWord = m_word->isChecked();
    config.regex = m_regex->isChecked();
    config.searchOpenFilesOnly = false; // Could add a checkbox
    config.openFilePaths = m_openFiles;

    m_worker = new FindInFilesWorker(config);
    m_thread = new QThread(this);
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::started, m_worker, &FindInFilesWorker::start);
    connect(m_worker, &FindInFilesWorker::resultFound, this, &FindInFiles::onResultFound);
    connect(m_worker, &FindInFilesWorker::progress, this, &FindInFiles::onProgress);
    connect(m_worker, &FindInFilesWorker::finished, this, &FindInFiles::onFinished);
    connect(m_worker, &FindInFilesWorker::error, this, &FindInFiles::onError);
    connect(m_worker, &FindInFilesWorker::finished, m_thread, &QThread::quit);
    connect(m_worker, &FindInFilesWorker::finished, m_worker, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);

    m_thread->start();
}

void FindInFiles::onResultFound(const FindInFilesResult &result)
{
    QTreeWidgetItem *item = new QTreeWidgetItem(m_results);
    QString relPath = result.filePath;
    if (!m_projectRoot.isEmpty() && result.filePath.startsWith(m_projectRoot)) {
        relPath = QDir(m_projectRoot).relativeFilePath(result.filePath);
    }
    item->setText(0, relPath);
    item->setText(1, QString::number(result.lineNumber));
    item->setText(2, result.lineText);
    item->setData(0, Qt::UserRole, result.filePath);
    item->setData(0, Qt::UserRole + 1, result.lineNumber);
    item->setData(0, Qt::UserRole + 2, result.column);
    item->setData(0, Qt::UserRole + 3, result.matchStart);
    item->setData(0, Qt::UserRole + 4, result.matchLength);
    m_results->addTopLevelItem(item);
}

void FindInFiles::onProgress(int processed, int total)
{
    m_status->setText(TR("Searching... %1/%2 files").arg(processed).arg(total));
    m_progress->setRange(0, total);
    m_progress->setValue(processed);
}

void FindInFiles::onFinished(int totalMatches, int filesWithMatches, int elapsedMs)
{
    m_progress->hide();
    m_searchBtn->setEnabled(true);
    m_cancelBtn->setEnabled(false);

    if (totalMatches == 0) {
        m_status->setText(TR("No matches found (%1 ms)").arg(elapsedMs));
    } else {
        m_status->setText(TR("%1 matches in %2 files (%3 ms)")
                          .arg(totalMatches).arg(filesWithMatches).arg(elapsedMs));
    }
}

void FindInFiles::onError(const QString &message)
{
    m_progress->hide();
    m_searchBtn->setEnabled(true);
    m_cancelBtn->setEnabled(false);
    m_status->setText(TR("Error: %1").arg(message));
}

void FindInFiles::onItemActivated(QTreeWidgetItem *item, int)
{
    QString path = item->data(0, Qt::UserRole).toString();
    int line = item->data(0, Qt::UserRole + 1).toInt();
    int column = item->data(0, Qt::UserRole + 2).toInt();
    emit openFileAt(path, line, column);
}

void FindInFiles::applyTheme(const Theme &theme)
{
    // One shared style sheet from Theme covers inputs, toggle buttons, the results
    // tree, headers, scroll bars, labels and the progress bar.
    setStyleSheet(theme.controlStyleSheet());

    const QColor iconColor = theme.onSurfaceVariant;
    m_searchBtn->setIcon(Icons::make("search", iconColor));
    m_cancelBtn->setIcon(Icons::make("close", iconColor));
    m_closeBtn->setIcon(Icons::make("close", iconColor));
}
