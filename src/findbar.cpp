#include "findbar.h"

#include "icons.h"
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

FindBar::FindBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("FindBar"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 8, 12, 8);
    root->setSpacing(6);

    // --- row 1: find ---
    auto *row1 = new QHBoxLayout;
    row1->setSpacing(4);
    m_find = new QLineEdit(this);
    m_find->setClearButtonEnabled(true);
    m_find->installEventFilter(this);
    m_info = new QLabel(this);
    m_info->setObjectName(QStringLiteral("FindInfo"));
    m_info->setProperty("state", QStringLiteral("normal"));
    m_info->setMinimumWidth(84);
    m_info->setAlignment(Qt::AlignVCenter | Qt::AlignHCenter);

    auto arrow = [this]() {
        auto *b = new QToolButton(this);
        b->setObjectName(QStringLiteral("FindBtn"));
        b->setIconSize(QSize(16, 16));
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    };
    m_prev = arrow();
    m_prev->setText(TR("Prev"));
    m_prev->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_next = arrow();
    m_next->setText(TR("Next"));
    m_next->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_case = makeOption(QStringLiteral("Aa"));
    m_word = makeOption(QStringLiteral("ab"));
    m_regex = makeOption(QStringLiteral(".*"));
    m_close = arrow();
    m_close->setText(TR("Close"));
    m_close->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

    row1->addWidget(m_find, 1);
    row1->addWidget(m_info);
    row1->addWidget(m_prev);
    row1->addWidget(m_next);
    row1->addSpacing(6);
    row1->addWidget(m_case);
    row1->addWidget(m_word);
    row1->addWidget(m_regex);
    row1->addSpacing(6);
    row1->addWidget(m_close);
    root->addLayout(row1);

    // --- row 2: replace ---
    m_replaceRow = new QWidget(this);
    auto *row2 = new QHBoxLayout(m_replaceRow);
    row2->setContentsMargins(0, 0, 0, 0);
    row2->setSpacing(4);
    m_replace = new QLineEdit(m_replaceRow);
    m_replace->installEventFilter(this);
    m_btnReplace = new QPushButton(m_replaceRow);
    m_btnReplace->setObjectName(QStringLiteral("FlatBtn"));
    m_btnReplace->setFocusPolicy(Qt::NoFocus);
    m_btnReplaceAll = new QPushButton(m_replaceRow);
    m_btnReplaceAll->setObjectName(QStringLiteral("FlatBtn"));
    m_btnReplaceAll->setFocusPolicy(Qt::NoFocus);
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
    setStyleSheet(theme.controlStyleSheet());
    m_prev->setIcon(Icons::make(QStringLiteral("chevron-up"), theme.onSurfaceVariant));
    m_next->setIcon(Icons::make(QStringLiteral("chevron-down"), theme.onSurfaceVariant));
    m_close->setIcon(Icons::make(QStringLiteral("close"), theme.onSurfaceVariant));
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
