#pragma once

#include "theme.h"

#include <QIcon>
#include <QWidget>

class QAction;
class QHBoxLayout;
class QMenu;
class QToolButton;
class QEvent;
class QShowEvent;

namespace bos {
class WindowControls;
}

// Single-line label that elides its text and is transparent to the mouse so the
// title bar underneath keeps handling drags.
class TitleLabel : public QWidget
{
public:
    explicit TitleLabel(QWidget *parent = nullptr);
    void setTexts(const QString &main, const QString &sub);
    void setColors(const QColor &main, const QColor &sub);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QString m_main;
    QString m_sub;
    QColor m_mainColor;
    QColor m_subColor;
};

// Custom title bar: toolbar buttons on the left, document title in the middle,
// window controls on the right. Replaces the native window decoration.
class TitleBar : public QWidget
{
    Q_OBJECT
public:
    explicit TitleBar(QWidget *parent = nullptr);

    QToolButton *addLeft(QAction *action);
    QToolButton *addRight(QAction *action);
    void addLeftSpacing(int px);
    void setMenuButton(QAction *action, QMenu *menu);

    void setTitle(const QString &main, const QString &sub, const QString &tooltip);
    void setColors(const QColor &main, const QColor &sub);
    void applyTheme(const Theme &theme);
    void updateWindowControls();

signals:
    void maximizeToggleRequested();

protected:
    void mousePressEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    QToolButton *makeButton(QAction *action, const char *objectName = "TitleBtn");
    // Saat jendela maximize, tombol jendela di titlebar disembunyikan;
    // kontrolnya diambil alih widget tombol jendela di panel atas.
    void syncControlsVisibility();

    QHBoxLayout *m_left = nullptr;
    QHBoxLayout *m_right = nullptr;
    TitleLabel *m_title = nullptr;
    QToolButton *m_menu = nullptr;
    bos::WindowControls *m_controls = nullptr;
};
