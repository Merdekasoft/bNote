#pragma once

#include "theme.h"

#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QTimer>
#include <QWidget>

class Editor;
class QPlainTextEdit;

// Sublime-style minimap: every word of the document is drawn as a tiny coloured bar
// (colours come from the syntax highlighter), the visible part of the editor is
// shaded, and clicking or dragging scrolls the editor.
class Minimap : public QWidget
{
    Q_OBJECT
public:
    explicit Minimap(Editor *editor = nullptr, QWidget *parent = nullptr);

    void setEditor(Editor *editor);
    void applyTheme(const Theme &theme);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    void scheduleUpdate();
    void scrollToY(qreal y);

    QPointer<QPlainTextEdit> m_edit;
    QList<QMetaObject::Connection> m_connections;
    QTimer m_updateTimer;
    Theme m_theme;
    bool m_dragging = false;
};
