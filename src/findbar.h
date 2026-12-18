#pragma once

#include "editor.h"
#include "thememanager.h"
#include "theme.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;

class FindBar : public QWidget
{
    Q_OBJECT
public:
    explicit FindBar(QWidget *parent = nullptr);

    SearchOptions options() const;
    void setReplaceVisible(bool visible);
    bool replaceVisible() const;
    void focusFind(const QString &seed);
    void setMatchInfo(int index, int total, bool invalidRegex);
    void setReplacedInfo(int count);
    void applyTheme(const Theme &theme);
    void retranslate();

signals:
    void searchChanged();
    void findNext();
    void findPrevious();
    void replaceOne();
    void replaceAllRequested();
    void closeRequested();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    QToolButton *makeOption(const QString &text);

    QLineEdit *m_find = nullptr;
    QLineEdit *m_replace = nullptr;
    QLabel *m_info = nullptr;
    QToolButton *m_prev = nullptr;
    QToolButton *m_next = nullptr;
    QToolButton *m_close = nullptr;
    QToolButton *m_case = nullptr;
    QToolButton *m_word = nullptr;
    QToolButton *m_regex = nullptr;
    QPushButton *m_btnReplace = nullptr;
    QPushButton *m_btnReplaceAll = nullptr;
    QWidget *m_replaceRow = nullptr;
    Theme m_theme = themeManager().theme();
};
