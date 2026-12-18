#pragma once

#include <QDialog>
#include <QFileSystemWatcher>
#include <QListView>
#include <QStandardItemModel>
#include <QStringList>

#include "theme.h"
class QLineEdit;
class QLabel;

struct GotoItem {
    enum Type { File, OpenFile, Line, Symbol, Search };
    Type type = File;
    QString path;
    QString displayName;
    QString preview;
    int line = 0;
    int column = 0;
};

class GotoAnything : public QDialog
{
    Q_OBJECT
public:
    explicit GotoAnything(QWidget *parent = nullptr);
    ~GotoAnything() override;

    void setProjectRoot(const QString &root);
    void addOpenFiles(const QStringList &files);
    void showDialog();
    void applyTheme(const Theme &theme);

signals:
    void fileSelected(const QString &path, int line, int column);
    void symbolSelected(const QString &path, int line, int column);
    void searchRequested(const QString &text);

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void closeEvent(QCloseEvent *e) override;

private:
    void setupUi();
    void populateList(const QString &filter);
    int fuzzyScore(const QString &haystack, const QString &needle) const;
    void scanProject();
    void activateCurrent();
    void updatePreview(const QModelIndex &index);

    QLineEdit *m_input = nullptr;
    QListView *m_list = nullptr;
    QLabel *m_preview = nullptr;
    QStandardItemModel *m_model = nullptr;
    QString m_projectRoot;
    QStringList m_openFiles;
    QList<GotoItem> m_items;
    QFileSystemWatcher m_watcher;
};