#pragma once

#include "editor.h"

#include <QWidget>
#include <QTreeWidget>
#include <QLineEdit>
#include <QThread>
#include <QMutex>
#include <QFuture>
#include <QFutureWatcher>

class QToolButton;
class QLabel;
class QProgressBar;

struct FindInFilesResult {
    QString filePath;
    int lineNumber;
    int column;
    QString lineText;
    int matchStart;
    int matchLength;
};

class FindInFilesWorker : public QObject
{
    Q_OBJECT
public:
    struct Config {
        QString searchText;
        QString rootPath;
        QStringList filePatterns;
        bool matchCase = false;
        bool wholeWord = false;
        bool regex = false;
        bool searchOpenFilesOnly = false;
        QStringList openFilePaths;
    };

    explicit FindInFilesWorker(const Config &config);

public slots:
    void start();
    void cancel();

signals:
    void resultFound(const FindInFilesResult &result);
    void progress(int filesProcessed, int totalFiles);
    void finished(int totalMatches, int filesWithMatches, int elapsedMs);
    void error(const QString &message);

private:
    Config m_config;
    QMutex m_mutex;
    bool m_cancelled = false;
    int m_totalMatches = 0;
    int m_filesWithMatches = 0;

    void searchFile(const QString &path);
    QStringList collectFiles() const;
};

class FindInFiles : public QWidget
{
    Q_OBJECT
public:
    explicit FindInFiles(QWidget *parent = nullptr);
    ~FindInFiles() override;

    void setProjectRoot(const QString &path);
    void setOpenFiles(const QStringList &files);
    void applyTheme(const Theme &theme);

signals:
    void openFileAt(const QString &path, int line, int column);
    void closeRequested();

private:
    void setupUi();
    void startSearch();
    void onResultFound(const FindInFilesResult &result);
    void onProgress(int processed, int total);
    void onFinished(int totalMatches, int filesWithMatches, int elapsedMs);
    void onError(const QString &message);
    void onItemActivated(QTreeWidgetItem *item, int column);

    QLineEdit *m_search = nullptr;
    QLineEdit *m_replace = nullptr;
    QLineEdit *m_filter = nullptr;
    QToolButton *m_case = nullptr;
    QToolButton *m_word = nullptr;
    QToolButton *m_regex = nullptr;
    QToolButton *m_searchBtn = nullptr;
    QToolButton *m_cancelBtn = nullptr;
    QToolButton *m_closeBtn = nullptr;
    QTreeWidget *m_results = nullptr;
    QLabel *m_status = nullptr;
    QProgressBar *m_progress = nullptr;

    QString m_projectRoot;
    QStringList m_openFiles;
    FindInFilesWorker *m_worker = nullptr;
    QThread *m_thread = nullptr;
    QFutureWatcher<void> *m_watcher = nullptr;
};
