#include "findinfiles.h"

#include "translator.h"
#include "thememanager.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QProgressBar>
#include <QStringConverter>
#include <QTextStream>
#include <QToolButton>
#include <QVBoxLayout>

#include <initializer_list>
#include <utility>

namespace {
constexpr int kControlHeight = 24;
constexpr int kLineNumberWidth = 5;

constexpr int kPathRole = Qt::UserRole;
constexpr int kLineRole = Qt::UserRole + 1;
constexpr int kColumnRole = Qt::UserRole + 2;
constexpr int kRelPathRole = Qt::UserRole + 5;

QString paintTokens(QString css, std::initializer_list<std::pair<const char *, QColor>> tokens)
{
    for (const auto &token : tokens)
        css.replace(QLatin1String(token.first), token.second.name(QColor::HexArgb));
    return css;
}
}

FindInFilesWorker::FindInFilesWorker(const Config &config)
    : m_config(config)
{
}

bool FindInFilesWorker::isCancelled()
{
    QMutexLocker locker(&m_mutex);
    return m_cancelled;
}

void FindInFilesWorker::start()
{
    // Pola dibuat sekali di sini, bukan untuk setiap file.
    QRegularExpression::PatternOptions opts = QRegularExpression::UseUnicodePropertiesOption;
    if (!m_config.matchCase)
        opts |= QRegularExpression::CaseInsensitiveOption;

    QString pattern = m_config.regex ? m_config.searchText : QRegularExpression::escape(m_config.searchText);
    if (!m_config.regex && m_config.wholeWord)
        pattern = QStringLiteral("\\b(?:") + pattern + QStringLiteral(")\\b");
    m_re = QRegularExpression(pattern, opts);

    if (!m_re.isValid()) {
        emit error(TR("Invalid regular expression"));
        return;
    }

    m_totalMatches = 0;
    m_filesWithMatches = 0;
    const QStringList files = collectFiles();
    const int total = files.size();
    int processed = 0;
    QElapsedTimer timer;
    timer.start();

    for (const QString &path : files) {
        if (isCancelled())
            break;

        searchFile(path);
        ++processed;
        if (processed % 10 == 0)
            emit progress(processed, total);
    }

    emit finished(m_totalMatches, m_filesWithMatches, int(timer.elapsed()));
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
    if (file.peek(8000).contains('\0')) // file biner dilewati
        return;

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    int lineNum = 0;
    bool fileHadMatch = false;

    while (!stream.atEnd()) {
        if (isCancelled())
            break;

        const QString line = stream.readLine();
        ++lineNum;

        QRegularExpressionMatchIterator it = m_re.globalMatch(line);
        while (it.hasNext()) {
            const QRegularExpressionMatch match = it.next();
            if (match.capturedLength() == 0)
                continue;

            FindInFilesResult result;
            result.filePath = path;
            result.lineNumber = lineNum;
            result.column = int(match.capturedStart()) + 1;
            result.lineText = line.trimmed();
            result.matchStart = int(match.capturedStart());
            result.matchLength = int(match.capturedLength());

            emit resultFound(result);
            ++m_totalMatches;
            fileHadMatch = true;
        }
    }

    if (fileHadMatch)
        ++m_filesWithMatches;
}

QStringList FindInFilesWorker::collectFiles() const
{
    QStringList files;

    if (m_config.searchOpenFilesOnly) {
        for (const QString &path : m_config.openFilePaths)
            if (!path.isEmpty() && QFile::exists(path))
                files.append(path);
        return files;
    }

    if (!QDir(m_config.rootPath).exists())
        return files;

    QDirIterator it(m_config.rootPath, m_config.filePatterns,
                    QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden,
                    QDirIterator::Subdirectories);

    while (it.hasNext()) {
        const QString path = it.next();
        if (path.contains(QLatin1String("/.git/"))) // seperti Sublime: lewati metadata git
            continue;
        if (QFileInfo(path).size() > 10 * 1024 * 1024) // lewati file > 10MB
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
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();
    applyTheme(themeManager().theme());
}

FindInFiles::~FindInFiles()
{
    if (m_worker)
        m_worker->cancel();
    if (m_thread) {
        m_thread->quit();
        m_thread->wait(5000);
    }
}

void FindInFiles::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 6, 8, 6);
    layout->setSpacing(4);

    auto makeButton = [this](const QString &text, const QString &tip) {
        auto *b = new QToolButton(this);
        b->setText(text);
        b->setToolTip(tip);
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        b->setFocusPolicy(Qt::NoFocus);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(kControlHeight);
        return b;
    };

    // Baris 1: kolom cari, opsi, tombol
    auto *searchRow = new QHBoxLayout;
    searchRow->setSpacing(2);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(TR("Find in files..."));
    m_search->setMinimumWidth(200);
    m_search->setFixedHeight(kControlHeight + 2);
    searchRow->addWidget(m_search, 1);

    m_regex = makeButton(QStringLiteral(".*"), TR("Regular expression"));
    m_regex->setCheckable(true);
    m_regex->setMinimumWidth(28);
    m_case = makeButton(QStringLiteral("Aa"), TR("Match case"));
    m_case->setCheckable(true);
    m_case->setMinimumWidth(28);
    m_word = makeButton(QStringLiteral("ab"), TR("Whole word"));
    m_word->setCheckable(true);
    m_word->setMinimumWidth(28);
    searchRow->addSpacing(2);
    searchRow->addWidget(m_regex);
    searchRow->addWidget(m_case);
    searchRow->addWidget(m_word);

    m_searchBtn = makeButton(TR("Find"), TR("Search"));
    m_cancelBtn = makeButton(TR("Cancel"), TR("Cancel"));
    m_cancelBtn->setEnabled(false);
    m_closeBtn = makeButton(QStringLiteral("\u00D7"), TR("Close Find in Files"));
    searchRow->addSpacing(8);
    searchRow->addWidget(m_searchBtn);
    searchRow->addWidget(m_cancelBtn);
    searchRow->addSpacing(4);
    searchRow->addWidget(m_closeBtn);
    layout->addLayout(searchRow);

    // Baris 2: pola file
    auto *optionsRow = new QHBoxLayout;
    optionsRow->setSpacing(2);

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(TR("File pattern (e.g. *.cpp, *.h)"));
    m_filter->setFixedHeight(kControlHeight + 2);
    optionsRow->addWidget(m_filter, 1);

    m_openOnly = makeButton(TR("Open files only"), TR("Search only in open files"));
    m_openOnly->setCheckable(true);
    optionsRow->addSpacing(2);
    optionsRow->addWidget(m_openOnly);
    layout->addLayout(optionsRow);

    // Hasil: dikelompokkan per file, nomor baris rata kanan, font monospace
    m_results = new QTreeWidget(this);
    m_results->setColumnCount(1);
    m_results->setHeaderHidden(true);
    m_results->setRootIsDecorated(false);
    m_results->setIndentation(0);
    m_results->setAlternatingRowColors(false);
    m_results->setUniformRowHeights(true);
    m_results->setSelectionMode(QAbstractItemView::SingleSelection);
    m_results->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_results->setContextMenuPolicy(Qt::CustomContextMenu);
    layout->addWidget(m_results, 1);

    // Baris status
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
    connect(m_filter, &QLineEdit::returnPressed, this, &FindInFiles::startSearch);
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
        // Baris judul membuka kecocokan pertama di file itu.
        QTreeWidgetItem *target = item->parent() ? item : (item->childCount() ? item->child(0) : nullptr);
        QMenu menu(this);
        auto *open = menu.addAction(TR("Open"));
        open->setEnabled(target != nullptr);
        connect(open, &QAction::triggered, this, [this, target] {
            if (target)
                onItemActivated(target, 0);
        });
        auto *copy = menu.addAction(TR("Copy Path"));
        connect(copy, &QAction::triggered, this, [item] {
            QGuiApplication::clipboard()->setText(item->data(0, kPathRole).toString());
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

void FindInFiles::setSearching(bool searching)
{
    m_searchBtn->setEnabled(!searching);
    m_cancelBtn->setEnabled(searching);
    if (!searching)
        m_progress->hide();
}

void FindInFiles::startSearch()
{
    if (m_worker) // pencarian sebelumnya masih berjalan
        return;

    const QString text = m_search->text().trimmed();
    if (text.isEmpty())
        return;

    m_results->clear();
    m_groups.clear();
    m_status->setText(TR("Searching..."));
    m_progress->setRange(0, 0);
    m_progress->show();
    setSearching(true);

    FindInFilesWorker::Config config;
    config.searchText = text;
    config.rootPath = m_projectRoot;
    const QStringList patterns = m_filter->text().split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &pattern : patterns) {
        const QString trimmed = pattern.trimmed();
        if (!trimmed.isEmpty())
            config.filePatterns << trimmed;
    }
    if (config.filePatterns.isEmpty())
        config.filePatterns << QStringLiteral("*");
    config.matchCase = m_case->isChecked();
    config.wholeWord = m_word->isChecked();
    config.regex = m_regex->isChecked();
    config.searchOpenFilesOnly = m_openOnly->isChecked();
    config.openFilePaths = m_openFiles;

    m_worker = new FindInFilesWorker(config);
    m_thread = new QThread(this);
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::started, m_worker, &FindInFilesWorker::start);
    connect(m_worker, &FindInFilesWorker::resultFound, this, &FindInFiles::onResultFound);
    connect(m_worker, &FindInFilesWorker::progress, this, &FindInFiles::onProgress);
    connect(m_worker, &FindInFilesWorker::finished, this, &FindInFiles::onFinished);
    connect(m_worker, &FindInFilesWorker::error, this, &FindInFiles::onError);

    // Selesai normal maupun gagal: hentikan thread dan bersihkan, lalu lepas pointer.
    connect(m_worker, &FindInFilesWorker::finished, m_thread, &QThread::quit);
    connect(m_worker, &FindInFilesWorker::error, m_thread, &QThread::quit);
    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, this, [this] {
        m_worker = nullptr;
        m_thread = nullptr;
        setSearching(false);
    });

    m_thread->start();
}

void FindInFiles::onResultFound(const FindInFilesResult &result)
{
    QTreeWidgetItem *group = m_groups.value(result.filePath, nullptr);
    if (!group) {
        QString relPath = result.filePath;
        if (!m_projectRoot.isEmpty() && result.filePath.startsWith(m_projectRoot))
            relPath = QDir(m_projectRoot).relativeFilePath(result.filePath);

        group = new QTreeWidgetItem(m_results);
        group->setText(0, relPath);
        group->setData(0, kPathRole, result.filePath);
        group->setData(0, kRelPathRole, relPath);
        QFont bold = m_results->font();
        bold.setBold(true);
        group->setFont(0, bold);
        group->setForeground(0, m_theme.primary);
        group->setExpanded(true);
        m_groups.insert(result.filePath, group);
    }

    auto *item = new QTreeWidgetItem(group);
    const QString number = QString::number(result.lineNumber).rightJustified(kLineNumberWidth);
    item->setText(0, QStringLiteral("  %1: %2").arg(number, result.lineText));
    item->setData(0, kPathRole, result.filePath);
    item->setData(0, kLineRole, result.lineNumber);
    item->setData(0, kColumnRole, result.column);
}

void FindInFiles::onProgress(int processed, int total)
{
    m_status->setText(TR("Searching... %1/%2 files").arg(processed).arg(total));
    m_progress->setRange(0, total);
    m_progress->setValue(processed);
}

void FindInFiles::onFinished(int totalMatches, int filesWithMatches, int elapsedMs)
{
    // Tampilkan jumlah kecocokan di setiap judul file.
    for (int i = 0; i < m_results->topLevelItemCount(); ++i) {
        QTreeWidgetItem *group = m_results->topLevelItem(i);
        group->setText(0, QStringLiteral("%1  (%2)")
                              .arg(group->data(0, kRelPathRole).toString())
                              .arg(group->childCount()));
    }

    if (totalMatches == 0) {
        m_status->setText(TR("No matches found (%1 ms)").arg(elapsedMs));
    } else {
        m_status->setText(TR("%1 matches in %2 files (%3 ms)")
                          .arg(totalMatches).arg(filesWithMatches).arg(elapsedMs));
    }
}

void FindInFiles::onError(const QString &message)
{
    m_status->setText(TR("Error: %1").arg(message));
}

void FindInFiles::onItemActivated(QTreeWidgetItem *item, int)
{
    if (!item)
        return;
    // Baris judul file hanya membuka/menutup daftar kecocokannya.
    if (!item->parent()) {
        item->setExpanded(!item->isExpanded());
        return;
    }
    const QString path = item->data(0, kPathRole).toString();
    const int line = item->data(0, kLineRole).toInt();
    const int column = item->data(0, kColumnRole).toInt();
    emit openFileAt(path, line, column);
}

void FindInFiles::applyTheme(const Theme &theme)
{
    m_theme = theme;

    // Panel kontrol rata seperti status bar; daftar hasil memakai warna editor
    // sehingga terasa seperti tab "Find Results" di Sublime.
    const QString panel = paintTokens(QStringLiteral(R"CSS(
QWidget#FindInFiles { background-color: @bar@; border-top: 1px solid @border@; }
QWidget#FindInFiles QLineEdit { background-color: @field@; color: @text@; border: 1px solid @outline@; border-radius: 3px; padding: 0px 6px; selection-background-color: @sel@; selection-color: @selText@; }
QWidget#FindInFiles QLineEdit:focus { border: 1px solid @accent@; }
QWidget#FindInFiles QToolButton { background-color: transparent; color: @muted@; border: none; border-radius: 3px; padding: 0px 10px; font-size: 12px; }
QWidget#FindInFiles QToolButton:hover { background-color: @hover@; color: @text@; border: none; }
QWidget#FindInFiles QToolButton:pressed { background-color: @pressed@; }
QWidget#FindInFiles QToolButton:checked { background-color: @sel@; color: @selText@; border: none; }
QWidget#FindInFiles QToolButton:disabled { color: @disabled@; background-color: transparent; }
QWidget#FindInFiles QTreeWidget { background-color: @field@; color: @text@; border: 1px solid @outline@; border-radius: 3px; }
QWidget#FindInFiles QTreeWidget::item { padding: 1px 4px; border-radius: 0px; }
QWidget#FindInFiles QProgressBar { border: none; border-radius: 2px; max-height: 4px; }
QWidget#FindInFiles QProgressBar::chunk { border-radius: 2px; }
)CSS"), {
        {"@bar@", theme.statusBackground},
        {"@border@", theme.tabBorder},
        {"@field@", theme.editorBackground},
        {"@text@", theme.onSurface},
        {"@muted@", theme.statusForeground},
        {"@disabled@", theme.onSurfaceVariant},
        {"@outline@", theme.outline},
        {"@sel@", theme.primaryContainer},
        {"@selText@", theme.onPrimaryContainer},
        {"@accent@", theme.primary},
        {"@hover@", theme.statusItemHover},
        {"@pressed@", theme.pressed},
    });

    setStyleSheet(theme.controlStyleSheet() + panel);

    // Warna judul file ikut berganti pada hasil yang sudah ada.
    for (int i = 0; m_results && i < m_results->topLevelItemCount(); ++i)
        m_results->topLevelItem(i)->setForeground(0, theme.primary);
}
