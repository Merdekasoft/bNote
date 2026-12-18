#pragma once

#include "theme.h"

#include <QDialog>
#include <QListWidget>
#include <QLineEdit>
#include <QStandardItemModel>
#include <QTimer>

class QAction;
class QModelIndex;

struct CommandItem {
    QString id;
    QString text;
    QString category;
    QString shortcut;
    QAction *action = nullptr;
    int lastUsed = 0;
    int useCount = 0;
};

class CommandPalette : public QDialog
{
    Q_OBJECT
public:
    explicit CommandPalette(QWidget *parent = nullptr);
    ~CommandPalette() override;

    void setCommands(const QList<QAction *> &actions);
    void showPalette();
    void applyTheme(const Theme &theme);

signals:
    void commandActivated(QAction *action);

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    bool eventFilter(QObject *obj, QEvent *e) override;

private:
    void setupUi();
    void populateList(const QString &filter);
    int fuzzyScore(const QString &haystack, const QString &needle) const;
    void activateCurrent();
    void updateShortcuts();

    QLineEdit *m_input = nullptr;
    QListView *m_list = nullptr;
    QStandardItemModel *m_model = nullptr;
    QList<CommandItem> m_commands;
    QTimer m_recentTimer;
    QMap<QString, int> m_recentOrder;
};