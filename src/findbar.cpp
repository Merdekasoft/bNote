#include "findbar.h"

#include "translator.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include <initializer_list>
#include <utility>

namespace {
constexpr int kControlHeight = 24;

QString paintTokens(QString css, std::initializer_list<std::pair<const char *, QColor>> tokens)
{
    for (const auto &token : tokens)
        css.replace(QLatin1String(token.first), token.second.name(QColor::HexArgb));
    return css;
}
}

FindBar::FindBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("FindBar"));
    setAttribute(Qt::WA_StyledBackground, true);

    // Panel bawah ala Sublime: rapat, rata, dan menyatu dengan status bar.
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 6, 8, 6);
    root->setSpacing(4);

    auto makeButton = [this]() {
        auto *b = new QToolButton(this);
        b->setObjectName(QStringLiteral("FindBtn"));
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        b->setFocusPolicy(Qt::NoFocus);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(kControlHeight);
        return b;
    };

    // --- baris 1: cari ---
    auto *row1 = new QHBoxLayout;
    row1->setSpacing(2);

    m_find = new QLineEdit(this);
    m_find->setFixedHeight(kControlHeight + 2);
    m_find->installEventFilter(this);

    m_info = new QLabel(this);
    m_info->setObjectName(QStringLiteral("FindInfo"));
    m_info->setProperty("state", QStringLiteral("normal"));
    m_info->setMinimumWidth(84);
    m_info->setAlignment(Qt::AlignVCenter | Qt::AlignHCenter);

    m_regex = makeOption(QStringLiteral(".*"));
    m_case = makeOption(QStringLiteral("Aa"));
    m_word = makeOption(QStringLiteral("ab"));

    m_prev = makeButton();
    m_prev->setText(TR("Prev"));
    m_next = makeButton();
    m_next->setText(TR("Next"));
    m_close = makeButton();
    m_close->setText(QStringLiteral("\u00D7"));

    row1->addWidget(m_find, 1);
    row1->addWidget(m_info);
    row1->addSpacing(2);
    row1->addWidget(m_regex);
    row1->addWidget(m_case);
    row1->addWidget(m_word);
    row1->addSpacing(8);
    row1->addWidget(m_prev);
    row1->addWidget(m_next);
    row1->addSpacing(4);
    row1->addWidget(m_close);
    root->addLayout(row1);

    // --- baris 2: ganti ---
    m_replaceRow = new QWidget(this);
    auto *row2 = new QHBoxLayout(m_replaceRow);
    row2->setContentsMargins(0, 0, 0, 0);
    row2->setSpacing(2);
    m_replace = new QLineEdit(m_replaceRow);
    m_replace->setFixedHeight(kControlHeight + 2);
    m_replace->installEventFilter(this);
    m_btnReplace = new QPushButton(m_replaceRow);
    m_btnReplace->setObjectName(QStringLiteral("FlatBtn"));
    m_btnReplace->setFocusPolicy(Qt::NoFocus);
    m_btnReplace->setCursor(Qt::PointingHandCursor);
    m_btnReplace->setFixedHeight(kControlHeight);
    m_btnReplaceAll = new QPushButton(m_replaceRow);
    m_btnReplaceAll->setObjectName(QStringLiteral("FlatBtn"));
    m_btnReplaceAll->setFocusPolicy(Qt::NoFocus);
    m_btnReplaceAll->setCursor(Qt::PointingHandCursor);
    m_btnReplaceAll->setFixedHeight(kControlHeight);
    row2->addWidget(m_replace, 1);
    row2->addWidget(m_btnReplace);
    row2->addWidget(m_btnReplaceAll);
    root->addWidget(m_replaceRow);
    m_replaceRow->hide();

    connect(m_find, &QLineEdit::textChanged, this, &FindBar::searchChanged);
    for (QToolButton *b : {m_case, m_word, m_regex})
        connect(b, &QToolButton::toggled, this, &FindBar::searchChanged);
    connect(m_next, &QToolButton::clicked, this, &FindBar::findNext);
    connect(m_prev, &QToolButton::clicked, this, &FindBar::findPrevious);
    connect(m_close, &QToolButton::clicked, this, &FindBar::closeRequested);
    connect(m_btnReplace, &QPushButton::clicked, this, &FindBar::replaceOne);
    connect(m_btnReplaceAll, &QPushButton::clicked, this, &FindBar::replaceAllRequested);

    setFocusProxy(m_find);
    retranslate();
    applyTheme(themeManager().theme());
}

QToolButton *FindBar::makeOption(const QString &text)
{
    auto *b = new QToolButton(this);
    b->setObjectName(QStringLiteral("FindBtn"));
    b->setText(text);
    b->setCheckable(true);
    b->setFocusPolicy(Qt::NoFocus);
    b->setCursor(Qt::PointingHandCursor);
    b->setFixedHeight(kControlHeight);
    b->setMinimumWidth(28);
    return b;
}

SearchOptions FindBar::options() const
{
    SearchOptions o;
    o.text = m_find->text();
    o.replacement = m_replace->text();
    o.matchCase = m_case->isChecked();
    o.wholeWord = m_word->isChecked();
    o.regex = m_regex->isChecked();
    return o;
}

void FindBar::setReplaceVisible(bool visible)
{
    m_replaceRow->setVisible(visible);
}

bool FindBar::replaceVisible() const
{
    return !m_replaceRow->isHidden();
}

void FindBar::focusFind(const QString &seed)
{
    if (!seed.isEmpty())
        m_find->setText(seed);
    m_find->setFocus(Qt::ShortcutFocusReason);
    m_find->selectAll();
}

void FindBar::setMatchInfo(int index, int total, bool invalidRegex)
{
    QString text;
    bool bad = false;
    if (m_find->text().isEmpty()) {
        text.clear();
    } else if (invalidRegex) {
        text = TR("Invalid pattern");
        bad = true;
    } else if (total == 0) {
        text = TR("No results");
        bad = true;
    } else {
        const QString t = total >= 10000 ? QStringLiteral("10000+") : QString::number(total);
        text = TR("%1 of %2").arg(index).arg(t);
    }
    m_info->setText(text);
    m_info->setProperty("state", bad ? QStringLiteral("error") : QStringLiteral("normal"));
    m_info->style()->unpolish(m_info);
    m_info->style()->polish(m_info);
}

void FindBar::setReplacedInfo(int count)
{
    m_info->setText(TR("%1 replaced").arg(count));
    m_info->setProperty("state", QStringLiteral("normal"));
    m_info->style()->unpolish(m_info);
    m_info->style()->polish(m_info);
}

void FindBar::applyTheme(const Theme &theme)
{
    m_theme = theme;

    // Style sheet bersama dulu, lalu aturan khusus FindBar (lebih spesifik) untuk
    // tampilan rata ala Sublime.
    const QString panel = paintTokens(QStringLiteral(R"CSS(
QWidget#FindBar { background-color: @bar@; border-top: 1px solid @border@; }
QWidget#FindBar QLineEdit { background-color: @field@; color: @text@; border: 1px solid @outline@; border-radius: 3px; padding: 0px 6px; selection-background-color: @sel@; selection-color: @selText@; }
QWidget#FindBar QLineEdit:focus { border: 1px solid @accent@; }
QWidget#FindBar QToolButton, QWidget#FindBar QPushButton { background-color: transparent; color: @muted@; border: none; border-radius: 3px; padding: 0px 10px; font-size: 12px; }
QWidget#FindBar QToolButton:hover, QWidget#FindBar QPushButton:hover { background-color: @hover@; color: @text@; border: none; }
QWidget#FindBar QToolButton:pressed, QWidget#FindBar QPushButton:pressed { background-color: @pressed@; }
QWidget#FindBar QToolButton:checked { background-color: @sel@; color: @selText@; border: none; }
QWidget#FindBar QToolButton:checked:hover { background-color: @sel@; color: @selText@; border: none; }
QWidget#FindBar QLabel#FindInfo { color: @muted@; background-color: transparent; }
QWidget#FindBar QLabel#FindInfo[state="error"] { color: @error@; }
)CSS"), {
        {"@bar@", theme.statusBackground},
        {"@border@", theme.tabBorder},
        {"@field@", theme.editorBackground},
        {"@text@", theme.onSurface},
        {"@muted@", theme.statusForeground},
        {"@outline@", theme.outline},
        {"@sel@", theme.primaryContainer},
        {"@selText@", theme.onPrimaryContainer},
        {"@accent@", theme.primary},
        {"@hover@", theme.statusItemHover},
        {"@pressed@", theme.pressed},
        {"@error@", theme.error},
    });

    setStyleSheet(theme.controlStyleSheet() + panel);
}

void FindBar::retranslate()
{
    m_find->setPlaceholderText(TR("Find"));
    m_replace->setPlaceholderText(TR("Replace with"));
    m_btnReplace->setText(TR("Replace"));
    m_btnReplaceAll->setText(TR("Replace All"));
    m_case->setToolTip(TR("Match case"));
    m_word->setToolTip(TR("Whole word"));
    m_regex->setToolTip(TR("Regular expression"));
    m_prev->setToolTip(TR("Find Previous"));
    m_next->setToolTip(TR("Find Next"));
    m_close->setToolTip(TR("Close"));
}

bool FindBar::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::KeyPress && (obj == m_find || obj == m_replace)) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            if (obj == m_replace) {
                emit replaceOne();
            } else if (ke->modifiers() & Qt::ShiftModifier) {
                emit findPrevious();
            } else {
                emit findNext();
            }
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void FindBar::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape) {
        emit closeRequested();
        e->accept();
        return;
    }
    QWidget::keyPressEvent(e);
}
