#pragma once

#include "theme.h"

#include <QWidget>
#include <QToolButton>

class BuildBar : public QWidget
{
    Q_OBJECT
public:
    explicit BuildBar(QWidget *parent = nullptr);
    void applyTheme(const Theme &theme);

signals:
    void buildRequested();
    void buildConfigRequested();
    void closeRequested();

private:
    QToolButton *m_buildBtn = nullptr;
    QToolButton *m_configBtn = nullptr;
};
