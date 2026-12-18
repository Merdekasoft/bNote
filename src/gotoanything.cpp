#include "gotoanything.h"

#include "translator.h"
#include "highlighter.h"
#include "thememanager.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPainter>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

class GotoDelegate : public QStyledItemDelegate
{
public:
    explicit GotoDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::paint(painter, option, index);

        QString type = index.data(Qt::UserRole + 1).toString();
        if (!type.isEmpty()) {
            QStyleOptionViewItem opt = option;
            initStyleOption(&opt, index);

            QRect rect = opt.rect;
            QFontMetrics fm(opt.font);
            int textWidth = fm.horizontalAdvance(type);
            int x = rect.left() + 8;

            painter->save();
            painter->setPen(opt.palette.color(QPalette::Disabled, QPalette::Text));
            painter->drawText(x, rect.top(), textWidth, rect.height(), Qt::AlignVCenter | Qt::AlignLeft, type);
            painter->restore();
        }
    }
};

GotoAnything::GotoAnything(QWidget *parent)
    : QDialog(parent, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint)
{
    setObjectName(QStringLiteral("GotoAnything"));
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setupUi();

    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        scanProject();
    });

    applyTheme(themeManager().theme());
}

GotoAnything::~GotoAnything() = default;

void GotoAnything::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Header with close button
    auto *header = new QHBoxLayout;
    header->setContentsMargins(8, 8, 8, 8);
    header->setSpacing(8);
    auto *headerLabel = new QLabel(TR("Goto Anything"), this);
    headerLabel->setStyleSheet(QLatin1String("font-weight: bold;"));
    header->addWidget(headerLabel);
    header->addStretch();
    auto *btnClose = new QToolButton(this);
    btnClose->setText(QLatin1String("×"));
    btnClose->setToolTip(TR("Close"));
    btnClose->setFocusPolicy(Qt::NoFocus);
    connect(btnClose, &QToolButton::clicked, this, &QDialog::reject);
    header->addWidget(btnClose);
    root->addLayout(header);

    auto *container = new QWidget(this);
    container->setObjectName(QStringLiteral("GotoContainer"));
    container->setAttribute(Qt::WA_StyledBackground, true);
    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    m_input = new QLineEdit(container);
    m_input->setPlaceholderText(TR("Go to file, @symbol, #search, :line"));
    m_input->setClearButtonEnabled(true);
    layout->addWidget(m_input);

    auto *splitter = new QWidget(container);
    auto *splitterLayout = new QHBoxLayout(splitter);
    splitterLayout->setContentsMargins(0, 0, 0, 0);
    splitterLayout->setSpacing(8);

    m_model = new QStandardItemModel(this);
    m_list = new QListView(splitter);
    m_list->setModel(m_model);
    m_list->setItemDelegate(new GotoDelegate(m_list));
    m_list->setUniformItemSizes(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setFocusPolicy(Qt::NoFocus);
    splitterLayout->addWidget(m_list, 3);

    m_preview = new QLabel(splitter);
    m_preview->setObjectName(QStringLiteral("GotoPreview"));
    m_preview->setWordWrap(true);
    m_preview->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_preview->setMinimumWidth(300);
    m_preview->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    m_preview->setFrameStyle(QFrame::StyledPanel);
    splitterLayout->addWidget(m_preview, 2);

    layout->addWidget(splitter, 1);
    root->addWidget(container);

    connect(m_input, &QLineEdit::textChanged, this, [this](const QString &text) {
        populateList(text);
    });
    connect(m_list->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex &idx) {
        updatePreview(idx);
    });
    connect(m_list, &QListView::clicked, this, [this](const QModelIndex &index) {
        if (index.isValid())
            activateCurrent();
    });

    resize(900, 500);
}

void GotoAnything::setProjectRoot(const QString &root)
{
    m_projectRoot = root;
    if (!root.isEmpty()) {
        m_watcher.addPath(root);
    }
    scanProject();
}

void GotoAnything::addOpenFiles(const QStringList &files)
{
    m_openFiles = files;
    populateList(m_input->text());
}

void GotoAnything::scanProject()
{
    m_items.clear();

    if (!m_projectRoot.isEmpty()) {
        QDir dir(m_projectRoot);
        QStringList filters;
        filters << QStringLiteral("*.cpp") << QStringLiteral("*.h") << QStringLiteral("*.hpp")
                << QStringLiteral("*.py") << QStringLiteral("*.js") << QStringLiteral("*.ts")
                << QStringLiteral("*.json") << QStringLiteral("*.md") << QStringLiteral("*.txt")
                << QStringLiteral("*.html") << QStringLiteral("*.css") << QStringLiteral("*.xml")
                << QStringLiteral("*.yaml") << QStringLiteral("*.yml") << QStringLiteral("*.toml")
                << QStringLiteral("*.ini") << QStringLiteral("*.conf") << QStringLiteral("*.sh")
                << QStringLiteral("*.sql") << QStringLiteral("*.java") << QStringLiteral("*.cs")
                << QStringLiteral("*.go") << QStringLiteral("*.rs") << QStringLiteral("*.php");

        QDirIterator it(m_projectRoot, filters, QDir::Files | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QString path = it.next();
            QString rel = QDir(m_projectRoot).relativeFilePath(path);
            GotoItem item;
            item.type = GotoItem::File;
            item.path = path;
            item.displayName = rel;
            m_items.append(item);
        }
    }

    // Add open files
    for (const QString &path : m_openFiles) {
        GotoItem item;
        item.type = GotoItem::OpenFile;
        item.path = path;
        item.displayName = QFileInfo(path).fileName() + QStringLiteral(" (open)");
        m_items.append(item);
    }
}

void GotoAnything::showDialog()
{
    if (QWidget *p = parentWidget()) {
        QPoint center = p->geometry().center();
        move(center.x() - width() / 2, center.y() - height() / 2);
    }

    m_input->clear();
    m_input->setFocus();
    show();
    raise();
    activateWindow();
}

void GotoAnything::populateList(const QString &filter)
{
    m_model->clear();
    m_model->setHorizontalHeaderLabels({QString()});

    QString text = filter.trimmed();
    if (text.isEmpty()) {
        // Show recent/open files first
        for (const GotoItem &item : m_items) {
            auto *stdItem = new QStandardItem(item.displayName);
            stdItem->setData(item.type == GotoItem::OpenFile ? TR("Open") : TR("File"), Qt::UserRole + 1);
            stdItem->setData(item.path, Qt::UserRole + 2);
            stdItem->setData(item.line, Qt::UserRole + 3);
            stdItem->setData(item.column, Qt::UserRole + 4);
            m_model->appendRow(stdItem);
        }
        if (m_model->rowCount() > 0)
            m_list->setCurrentIndex(m_model->index(0, 0));
        return;
    }

    // Parse prefix
    GotoItem::Type filterType = GotoItem::File;
    QString needle = text;

    if (text.startsWith(QLatin1Char('@'))) {
        filterType = GotoItem::Symbol;
        needle = text.mid(1).trimmed();
    } else if (text.startsWith(QLatin1Char('#'))) {
        filterType = GotoItem::Search;
        needle = text.mid(1).trimmed();
    } else if (text.startsWith(QLatin1Char(':'))) {
        filterType = GotoItem::Line;
        needle = text.mid(1).trimmed();
    }

    QList<std::pair<int, int>> scored;

    for (int i = 0; i < m_items.size(); ++i) {
        const GotoItem &item = m_items[i];

        if (filterType == GotoItem::Line) {
            // Line numbers handled by current editor
            continue;
        }
        if (filterType == GotoItem::Symbol) {
            // Symbols extracted from current file
            continue;
        }
        if (filterType == GotoItem::Search) {
            // Search handled by Find in Files
            continue;
        }

        int score = fuzzyScore(item.displayName.toLower(), needle.toLower());
        if (score > 0 || needle.isEmpty()) {
            scored.append({score, i});
        }
    }

    std::sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) {
        return a.first > b.first;
    });

    for (const auto &p : scored) {
        const GotoItem &item = m_items[p.second];
        auto *stdItem = new QStandardItem(item.displayName);
        stdItem->setData(item.type == GotoItem::OpenFile ? TR("Open") : TR("File"), Qt::UserRole + 1);
        stdItem->setData(item.path, Qt::UserRole + 2);
        stdItem->setData(item.line, Qt::UserRole + 3);
        stdItem->setData(item.column, Qt::UserRole + 4);
        m_model->appendRow(stdItem);
    }

    if (m_model->rowCount() > 0) {
        m_list->setCurrentIndex(m_model->index(0, 0));
    }
}

int GotoAnything::fuzzyScore(const QString &haystack, const QString &needle) const
{
    if (needle.isEmpty())
        return 1000;

    int score = 0;
    int h = 0, n = 0;
    int lastMatch = -10;

    while (h < haystack.length() && n < needle.length()) {
        if (haystack[h] == needle[n]) {
            int bonus = 1;
            if (h == 0 || haystack[h - 1] == QLatin1Char(' ') || haystack[h - 1] == QLatin1Char('_')
                || haystack[h - 1] == QLatin1Char('/') || haystack[h - 1] == QLatin1Char('-'))
                bonus += 10;
            if (h == lastMatch + 1)
                bonus += 5;
            score += bonus;
            lastMatch = h;
            ++n;
        }
        ++h;
    }

    if (n < needle.length())
        return 0;

    score -= (haystack.length() - needle.length()) / 10;
    return qMax(1, score);
}

void GotoAnything::activateCurrent()
{
    QModelIndex idx = m_list->currentIndex();
    if (!idx.isValid())
        return;

    QString path = idx.data(Qt::UserRole + 2).toString();
    int line = idx.data(Qt::UserRole + 3).toInt();
    int column = idx.data(Qt::UserRole + 4).toInt();

    if (!path.isEmpty()) {
        emit fileSelected(path, line, column);
        accept();
    }
}

void GotoAnything::updatePreview(const QModelIndex &index)
{
    if (!index.isValid()) {
        m_preview->clear();
        return;
    }

    QString path = index.data(Qt::UserRole + 2).toString();
    if (path.isEmpty() || !QFile::exists(path)) {
        m_preview->clear();
        return;
    }

    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        QString text = QString::fromUtf8(file.read(2000));
        m_preview->setText(text);
        file.close();
    }
}

void GotoAnything::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape) {
        reject();
        return;
    }

    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        activateCurrent();
        return;
    }

    if (e->key() == Qt::Key_Down) {
        QModelIndex idx = m_list->currentIndex();
        if (idx.row() < m_model->rowCount() - 1) {
            m_list->setCurrentIndex(m_model->index(idx.row() + 1, 0));
        }
        e->accept();
        return;
    }

    if (e->key() == Qt::Key_Up) {
        QModelIndex idx = m_list->currentIndex();
        if (idx.row() > 0) {
            m_list->setCurrentIndex(m_model->index(idx.row() - 1, 0));
        }
        e->accept();
        return;
    }

    QDialog::keyPressEvent(e);
}

void GotoAnything::closeEvent(QCloseEvent *e)
{
    e->accept();
}

void GotoAnything::applyTheme(const Theme &theme)
{
    // The shared Theme style sheet covers the container, input, list and preview.
    setPalette(theme.toPalette());
    setStyleSheet(theme.controlStyleSheet());
}
