#pragma once

#include <QEvent>
#include <QEnterEvent>
#include <QMouseEvent>
#include <QString>
#include <QTabBar>
#include <QVector>
#include <QWidget>

class QPainter;
class QPaintEvent;
class QSplitter;
class QStackedWidget;
class QToolButton;
struct Theme;
class SublimeTabBar;

class SublimeTabWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SublimeTabWidget(QWidget *parent, const Theme *theme, QWidget *sidebar, QWidget *minimap);

    SublimeTabBar *tabBar() const { return m_tabBar; }
    QSplitter *splitter() const { return m_splitter; }

    int addTab(QWidget *page, const QString &label);
    int count() const;
    QWidget *widget(int index) const;
    QWidget *currentWidget() const;
    int currentIndex() const;
    void setCurrentIndex(int index);
    int indexOf(QWidget *page) const;
    void removeTab(int index);
    void setTabText(int index, const QString &text);
    void setTabToolTip(int index, const QString &text);
    void setTabModified(int index, bool modified);

signals:
    void currentChanged(int index);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void updateNavButtons();
    void refreshIcons(const Theme *theme);
    void showTabList();

    const Theme *m_theme;
    SublimeTabBar *m_tabBar;
    QSplitter *m_splitter;
    QStackedWidget *m_stack;
    QToolButton *m_prevButton = nullptr;
    QToolButton *m_nextButton = nullptr;
    QToolButton *m_listButton = nullptr;
};

class SublimeTabBar : public QTabBar
{
    Q_OBJECT

public:
    static constexpr int kHeight = 30;

    explicit SublimeTabBar(QWidget *parent, const Theme *theme);

    void paintEvent(QPaintEvent *event) override;
    void setTabModified(int index, bool modified);
    bool isTabModified(int index) const;

signals:
    void tabsChanged();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void tabInserted(int index) override;
    void tabRemoved(int index) override;
    QSize tabSizeHint(int index) const override;
    QSize minimumTabSizeHint(int index) const override;

private:
    QRect closeRect(int index) const;
    bool isCloseVisible(int index) const;
    void drawTab(QPainter &painter, int index);

    const Theme *m_theme;
    QVector<bool> m_modified;
    int m_hoverIndex = -1;
    int m_closeHover = -1;
};
