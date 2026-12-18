#pragma once

#include <QWidget>
#include "theme.h"
#include <QFileSystemModel>
#include <QTreeView>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QToolBar>

class ProjectSidebar : public QWidget
{
    Q_OBJECT
public:
    explicit ProjectSidebar(QWidget *parent = nullptr);
    ~ProjectSidebar() override;

    void setRootPath(const QString &path);
    QString rootPath() const;
    void refresh();
    void applyTheme(const Theme &theme);

signals:
    void fileOpened(const QString &path);
    void folderOpened(const QString &path);
    void closeRequested();

protected:
    void contextMenuEvent(QContextMenuEvent *e) override;

private:
    void setupUi();
    void setupContextMenu();

    QTreeView *m_tree = nullptr;
    QFileSystemModel *m_model = nullptr;
    QLineEdit *m_filter = nullptr;
    QToolButton *m_closeBtn = nullptr;
    QString m_rootPath;
    QStringList m_nameFilters;
    QMenu *m_contextMenu = nullptr;
};
