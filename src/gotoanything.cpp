#include "gotoanything.h"

#include "translator.h"
#include "thememanager.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QPainter>
#include <QSet>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <algorithm>
#include <initializer_list>
#include <utility>

namespace {
constexpr int kDialogWidth = 640;
constexpr int kRowHeight = 28;
constexpr int kMaxVisibleRows = 10;
constexpr int kMaxRows = 300;
constexpr int kTopOffset = 56;

constexpr int kTagRole = Qt::UserRole + 1;
constexpr int kPathRole = Qt::UserRole + 2;
constexpr int kLineRole = Qt::UserRole + 3;
constexpr int kColumnRole = Qt::UserRole + 4;
constexpr int kFolderRole = Qt::UserRole + 5;

QString paintTokens(QString css, std::initializer_list<std::pair<const char *, QColor>> tokens)
{
    for (const auto &token : tokens)
        css.replace(QLatin1String(token.first), token.second.name(QColor::HexArgb));
    return css;
}
}

// Baris hasil: nama file di kiri, folder redup di sampingnya, label "Open" di kanan.
class GotoDelegate : public QStyledItemDelegate
{
public:
    explicit GotoDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    void setTheme(const Theme &theme) { m_theme = theme; }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        return QSize(0, kRowHeight);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::TextAntialiasing, true);

        const QRect row = option.rect;
        const bool selected = option.state & QStyle::State_Selected;
        const bool hovered = option.state & QStyle::State_MouseOver;
        if (selected)
            painter->fillRect(row, m_theme.primaryContainer);
        else if (hovered)
            painter->fillRect(row, m_theme.hover);

        const QString name = index.data(Qt::DisplayRole).toString();
        const QString folder = index.data(kFolderRole).toString();
        const QString tag = index.data(kTagRole).toString();

        const QFontMetrics fm(option.font);
        painter->setFont(option.font);

        QRect content = row.adjusted(14, 0, -14, 0);

        if (!tag.isEmpty()) {
            painter->setPen(m_theme.onSurfaceVariant);
            painter->drawText(content, Qt::AlignVCenter | Qt::AlignRight, tag);
            content.setRight(content.right() - fm.horizontalAdvance(tag) - 12);
        }

        const QString shownName = fm.elidedText(name, Qt::ElideMiddle, qMax(0, content.width()));
        painter->setPen(selected ? m_theme.onPrimaryContainer : m_theme.onSurface);
        painter->drawText(content, Qt::AlignVCenter | Qt::AlignLeft, shownName);

        if (!folder.isEmpty()) {
            const int nameWidth = fm.horizontalAdvance(shownName);
            const int available = content.width() - nameWidth - 10;
            if (available > 40) {
                painter->setPen(m_theme.onSurfaceVariant);
                const QRect folderRect(content.left() + nameWidth + 10, content.top(), available, content.height());
                painter->drawText(folderRect, Qt::AlignVCenter | Qt::AlignLeft,
                                  fm.elidedText(folder, Qt::ElideLeft, available));
            }
        }

        painter->restore();
    }

private:
    Theme m_theme = themeManager().theme();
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
        populateList(m_input->text());
    });

    applyTheme(themeManager().theme());
}

GotoAnything::~GotoAnything() = default;

void GotoAnything::setupUi()
{
    // Seperti Sublime: satu kotak melayang di atas tengah jendela, kolom ketik di atas,
    // daftar hasil di bawahnya, tanpa judul dan tanpa panel pratinjau.
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *container = new QWidget(this);
    container->setObjectName(QStringLiteral("GotoContainer"));
    container->setAttribute(Qt::WA_StyledBackground, true);
    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 6);
    layout->setSpacing(0);

    m_input = new QLineEdit(container);
    m_input->setPlaceholderText(TR("Go to file, @symbol, #search, :line"));
    layout->addWidget(m_input);

    m_model = new QStandardItemModel(this);
    m_list = new QListView(container);
    m_list->setModel(m_model);
    m_list->setItemDelegate(new GotoDelegate(m_list));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setUniformItemSizes(true);
    m_list->setMouseTracking(true);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(m_list);
    root->addWidget(container);

    connect(m_input, &QLineEdit::textChanged, this, [this](const QString &text) {
        populateList(text);
    });
    connect(m_list, &QListView::clicked, this, [this](const QModelIndex &index) {
        if (index.isValid())
            activateCurrent();
    });

    setFixedWidth(kDialogWidth);
    updateListHeight();
}

void GotoAnything::setProjectRoot(const QString &root)
{
    m_projectRoot = root;
    if (!root.isEmpty())
        m_watcher.addPath(root);
    scanProject();
}

void GotoAnything::addOpenFiles(const QStringList &files)
{
    m_openFiles = files;
    rebuildItems();
    populateList(m_input->text());
}

void GotoAnything::scanProject()
{
    m_projectFiles.clear();

    if (!m_projectRoot.isEmpty()) {
        const QStringList filters = {
            QStringLiteral("*.cpp"), QStringLiteral("*.h"), QStringLiteral("*.hpp"),
            QStringLiteral("*.py"), QStringLiteral("*.js"), QStringLiteral("*.ts"),
            QStringLiteral("*.json"), QStringLiteral("*.md"), QStringLiteral("*.txt"),
            QStringLiteral("*.html"), QStringLiteral("*.css"), QStringLiteral("*.xml"),
            QStringLiteral("*.yaml"), QStringLiteral("*.yml"), QStringLiteral("*.toml"),
            QStringLiteral("*.ini"), QStringLiteral("*.conf"), QStringLiteral("*.sh"),
            QStringLiteral("*.sql"), QStringLiteral("*.java"), QStringLiteral("*.cs"),
            QStringLiteral("*.go"), QStringLiteral("*.rs"), QStringLiteral("*.php")};

        QDirIterator it(m_projectRoot, filters, QDir::Files | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);
        while (it.hasNext())
            m_projectFiles.append(it.next());
    }

    rebuildItems();
}

void GotoAnything::rebuildItems()
{
    m_items.clear();

    const QDir root(m_projectRoot);
    auto folderOf = [&](const QString &path) -> QString {
        const QString dir = QFileInfo(path).absolutePath();
        if (m_projectRoot.isEmpty())
            return dir;
        const QString rel = root.relativeFilePath(dir);
        if (rel == QLatin1String("."))
            return QString();
        return rel.startsWith(QLatin1String("..")) ? dir : rel;
    };

    // File yang sedang terbuka tampil lebih dulu dan tidak muncul dua kali.
    const QSet<QString> open(m_openFiles.begin(), m_openFiles.end());
    for (const QString &path : m_openFiles) {
        GotoItem item;
        item.type = GotoItem::OpenFile;
        item.path = path;
        item.displayName = QFileInfo(path).fileName();
        item.preview = folderOf(path);
        m_items.append(item);
    }

    for (const QString &path : m_projectFiles) {
        if (open.contains(path))
            continue;
        GotoItem item;
        item.type = GotoItem::File;
        item.path = path;
        item.displayName = QFileInfo(path).fileName();
        item.preview = folderOf(path);
        m_items.append(item);
    }
}

void GotoAnything::showDialog()
{
    m_input->clear();
    populateList(QString());

    if (QWidget *p = parentWidget()) {
        const QWidget *w = p->window();
        const QRect frame(w->mapToGlobal(QPoint(0, 0)), w->size());
        move(frame.center().x() - width() / 2, frame.top() + kTopOffset);
    }

    show();
    raise();
    activateWindow();
    m_input->setFocus();
}

void GotoAnything::populateList(const QString &filter)
{
    m_model->clear();

    auto addRow = [this](const GotoItem &item) {
        auto *row = new QStandardItem(item.displayName);
        row->setEditable(false);
        row->setToolTip(item.path);
        row->setData(item.type == GotoItem::OpenFile ? TR("Open") : QString(), kTagRole);
        row->setData(item.path, kPathRole);
        row->setData(item.line, kLineRole);
        row->setData(item.column, kColumnRole);
        row->setData(item.preview, kFolderRole);
        m_model->appendRow(row);
    };

    const QString text = filter.trimmed();

    if (text.isEmpty()) {
        for (int i = 0; i < m_items.size() && m_model->rowCount() < kMaxRows; ++i)
            addRow(m_items[i]);
    } else if (text.startsWith(QLatin1Char('@')) || text.startsWith(QLatin1Char('#'))
               || text.startsWith(QLatin1Char(':'))) {
        // Symbol, pencarian, dan nomor baris ditangani oleh editor aktif.
    } else {
        const QString needle = text.toLower();
        QList<std::pair<int, int>> scored;

        for (int i = 0; i < m_items.size(); ++i) {
            const GotoItem &item = m_items[i];
            const QString name = item.displayName.toLower();
            const QString full = item.preview.isEmpty() ? name
                                                        : item.preview.toLower() + QLatin1Char('/') + name;
            int score = fuzzyScore(full, needle);
            if (score <= 0)
                continue;
            // Kecocokan pada nama file lebih berharga daripada pada folder.
            const int nameScore = fuzzyScore(name, needle);
            if (nameScore > 0)
                score += 50 + nameScore;
            scored.append({score, i});
        }

        std::stable_sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) {
            return a.first > b.first;
        });

        for (const auto &p : scored) {
            if (m_model->rowCount() >= kMaxRows)
                break;
            addRow(m_items[p.second]);
        }
    }

    if (m_model->rowCount() > 0)
        m_list->setCurrentIndex(m_model->index(0, 0));
    updateListHeight();
}

void GotoAnything::updateListHeight()
{
    const int rows = m_model->rowCount();
    m_list->setVisible(rows > 0);
    m_list->setFixedHeight(qMin(rows, kMaxVisibleRows) * kRowHeight + 2 * m_list->frameWidth());
    if (layout())
        layout()->activate();
    adjustSize();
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
    const QModelIndex idx = m_list->currentIndex();
    if (!idx.isValid())
        return;

    const QString path = idx.data(kPathRole).toString();
    const int line = idx.data(kLineRole).toInt();
    const int column = idx.data(kColumnRole).toInt();

    if (!path.isEmpty()) {
        emit fileSelected(path, line, column);
        accept();
    }
}

void GotoAnything::keyPressEvent(QKeyEvent *e)
{
    auto moveSelection = [this](int delta, bool wrap) {
        const int rows = m_model->rowCount();
        if (rows == 0)
            return;
        int row = m_list->currentIndex().row() + delta;
        if (wrap)
            row = (row % rows + rows) % rows;
        else
            row = qBound(0, row, rows - 1);
        m_list->setCurrentIndex(m_model->index(row, 0));
    };

    switch (e->key()) {
    case Qt::Key_Escape:
        reject();
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        activateCurrent();
        return;
    case Qt::Key_Down:
        moveSelection(1, true);
        e->accept();
        return;
    case Qt::Key_Up:
        moveSelection(-1, true);
        e->accept();
        return;
    case Qt::Key_PageDown:
        moveSelection(kMaxVisibleRows, false);
        e->accept();
        return;
    case Qt::Key_PageUp:
        moveSelection(-kMaxVisibleRows, false);
        e->accept();
        return;
    default:
        break;
    }

    QDialog::keyPressEvent(e);
}

void GotoAnything::closeEvent(QCloseEvent *e)
{
    e->accept();
}

void GotoAnything::applyTheme(const Theme &theme)
{
    setPalette(theme.toPalette());

    const QString popup = paintTokens(QStringLiteral(R"CSS(
QWidget#GotoContainer QLineEdit { background-color: transparent; color: @text@; border: none; border-bottom: 1px solid @outline@; border-radius: 0px; padding: 10px 14px; font-size: 15px; }
QWidget#GotoContainer QLineEdit:focus { border: none; border-bottom: 1px solid @outline@; }
QWidget#GotoContainer QListView { background-color: transparent; border: none; border-radius: 0px; outline: 0; }
)CSS"), {
        {"@text@", theme.onSurface},
        {"@outline@", theme.outline},
    });

    setStyleSheet(theme.controlStyleSheet() + popup);

    if (auto *delegate = dynamic_cast<GotoDelegate *>(m_list->itemDelegate())) {
        delegate->setTheme(theme);
        m_list->viewport()->update();
    }
}
