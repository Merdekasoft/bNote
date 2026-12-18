#include "commandpalette.h"

#include "translator.h"
#include "thememanager.h"

#include <QApplication>
#include <QDateTime>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QPainter>
#include <QSettings>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

class CommandDelegate : public QStyledItemDelegate
{
public:
    explicit CommandDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::paint(painter, option, index);

        QString shortcut = index.data(Qt::UserRole + 1).toString();
        if (!shortcut.isEmpty()) {
            QStyleOptionViewItem opt = option;
            initStyleOption(&opt, index);

            QRect rect = opt.rect;
            QFontMetrics fm(opt.font);
            int textWidth = fm.horizontalAdvance(shortcut);
            int x = rect.right() - textWidth - 16;

            painter->save();
            painter->setPen(opt.palette.color(QPalette::Disabled, QPalette::Text));
            painter->drawText(x, rect.top(), textWidth, rect.height(), Qt::AlignVCenter | Qt::AlignRight, shortcut);
            painter->restore();
        }
    }
};

CommandPalette::CommandPalette(QWidget *parent)
    : QDialog(parent, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint)
{
    setObjectName(QStringLiteral("CommandPalette"));
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setupUi();

    m_recentTimer.setSingleShot(true);
    m_recentTimer.setInterval(500);
    connect(&m_recentTimer, &QTimer::timeout, this, [this] { updateShortcuts(); });

    applyTheme(themeManager().theme());
}

CommandPalette::~CommandPalette() = default;

void CommandPalette::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Header with close button
    auto *header = new QHBoxLayout;
    header->setContentsMargins(8, 8, 8, 8);
    header->setSpacing(8);
    auto *headerLabel = new QLabel(TR("Command Palette"), this);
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

    // Container with rounded corners
    auto *container = new QWidget(this);
    container->setObjectName(QStringLiteral("CommandContainer"));
    container->setAttribute(Qt::WA_StyledBackground, true);
    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    m_input = new QLineEdit(container);
    m_input->setPlaceholderText(TR("Type a command..."));
    m_input->setClearButtonEnabled(true);
    m_input->installEventFilter(this);
    layout->addWidget(m_input);

    m_model = new QStandardItemModel(this);
    m_list = new QListView(container);
    m_list->setModel(m_model);
    m_list->setItemDelegate(new CommandDelegate(m_list));
    m_list->setUniformItemSizes(true);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setFocusPolicy(Qt::NoFocus);
    m_list->installEventFilter(this);
    layout->addWidget(m_list, 1);

    root->addWidget(container);

    connect(m_input, &QLineEdit::textChanged, this, [this](const QString &text) {
        populateList(text);
    });
    connect(m_list, &QListView::clicked, this, [this](const QModelIndex &index) {
        if (index.isValid())
            activateCurrent();
    });

    resize(600, 400);
}

void CommandPalette::setCommands(const QList<QAction *> &actions)
{
    m_commands.clear();
    m_commands.reserve(actions.size());

    QSettings settings;
    QVariantMap recentData = settings.value(QStringLiteral("commandPalette/recent")).toMap();
    QVariantMap countData = settings.value(QStringLiteral("commandPalette/count")).toMap();

    for (QAction *a : actions) {
        if (!a || a->text().isEmpty())
            continue;

        QString id = a->objectName();
        if (id.isEmpty())
            id = a->property("trKey").toString();

        CommandItem item;
        item.id = id;
        item.text = a->text().split(QLatin1Char('\t')).first(); // Remove shortcut from text
        item.action = a;
        item.shortcut = a->shortcut().toString(QKeySequence::NativeText);
        item.lastUsed = recentData.value(id, 0).toInt();
        item.useCount = countData.value(id, 0).toInt();

        // Determine category from parent menu
        if (QWidget *w = a->parentWidget()) {
            if (QMenu *menu = qobject_cast<QMenu *>(w)) {
                item.category = menu->title().remove(QLatin1Char('&'));
            }
        }

        m_commands.append(item);
    }

    // Sort by usage (recent first)
    std::sort(m_commands.begin(), m_commands.end(), [](const CommandItem &a, const CommandItem &b) {
        if (a.lastUsed != b.lastUsed)
            return a.lastUsed > b.lastUsed;
        return a.useCount > b.useCount;
    });

    populateList(QString());
}

void CommandPalette::populateList(const QString &filter)
{
    m_model->clear();
    m_model->setHorizontalHeaderLabels({QString()});

    QString needle = filter.trimmed().toLower();
    QList<std::pair<int, int>> scored; // score, index

    for (int i = 0; i < m_commands.size(); ++i) {
        const CommandItem &cmd = m_commands[i];
        int score = fuzzyScore(cmd.text.toLower() + QLatin1Char(' ') + cmd.category.toLower() + QLatin1Char(' ') + cmd.shortcut.toLower(), needle);
        if (score > 0 || needle.isEmpty()) {
            scored.append({score, i});
        }
    }

    // Sort by score descending, then by recent usage
    std::sort(scored.begin(), scored.end(), [this](const auto &a, const auto &b) {
        if (a.first != b.first)
            return a.first > b.first;
        return m_commands[a.second].lastUsed > m_commands[b.second].lastUsed;
    });

    for (const auto &p : scored) {
        const CommandItem &cmd = m_commands[p.second];
        auto *item = new QStandardItem(cmd.text);
        item->setData(cmd.shortcut, Qt::UserRole + 1);
        item->setData(cmd.category, Qt::UserRole + 2);
        item->setData(p.second, Qt::UserRole + 3); // command index
        m_model->appendRow(item);
    }

    if (m_model->rowCount() > 0) {
        m_list->setCurrentIndex(m_model->index(0, 0));
    }
}

int CommandPalette::fuzzyScore(const QString &haystack, const QString &needle) const
{
    if (needle.isEmpty())
        return 1000; // Base score for empty filter

    int score = 0;
    int h = 0, n = 0;
    int lastMatch = -10;
    bool inWord = false;

    while (h < haystack.length() && n < needle.length()) {
        if (haystack[h] == needle[n]) {
            int bonus = 1;
            if (h == 0 || haystack[h - 1] == QLatin1Char(' ') || haystack[h - 1] == QLatin1Char('_'))
                bonus += 10; // Word boundary
            if (h == lastMatch + 1)
                bonus += 5; // Consecutive
            score += bonus;
            lastMatch = h;
            ++n;
        }
        ++h;
    }

    if (n < needle.length())
        return 0; // Not all characters matched

    // Penalize longer haystacks
    score -= (haystack.length() - needle.length()) / 10;
    return qMax(1, score);
}

void CommandPalette::showPalette()
{
    // Center on parent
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

void CommandPalette::keyPressEvent(QKeyEvent *e)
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

void CommandPalette::closeEvent(QCloseEvent *e)
{
    e->accept();
}

bool CommandPalette::eventFilter(QObject *obj, QEvent *e)
{
    if (obj == m_list && e->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(e);
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            activateCurrent();
            return true;
        }
    }
    return QDialog::eventFilter(obj, e);
}

void CommandPalette::activateCurrent()
{
    QModelIndex idx = m_list->currentIndex();
    if (!idx.isValid())
        return;

    int cmdIndex = idx.data(Qt::UserRole + 3).toInt();
    if (cmdIndex >= 0 && cmdIndex < m_commands.size()) {
        CommandItem &cmd = m_commands[cmdIndex];
        if (cmd.action) {
            // Update usage stats
            cmd.lastUsed = QDateTime::currentSecsSinceEpoch();
            cmd.useCount++;

            QSettings settings;
            QVariantMap recentData = settings.value(QStringLiteral("commandPalette/recent")).toMap();
            QVariantMap countData = settings.value(QStringLiteral("commandPalette/count")).toMap();
            recentData[cmd.id] = cmd.lastUsed;
            countData[cmd.id] = cmd.useCount;
            settings.setValue(QStringLiteral("commandPalette/recent"), recentData);
            settings.setValue(QStringLiteral("commandPalette/count"), countData);

            emit commandActivated(cmd.action);
            accept();
        }
    }
}

void CommandPalette::updateShortcuts()
{
    // Called periodically to refresh shortcut display
    populateList(m_input->text());
}

void CommandPalette::applyTheme(const Theme &theme)
{
    // The shared Theme style sheet covers the container, input and list view.
    setPalette(theme.toPalette());
    setStyleSheet(theme.controlStyleSheet());
}
