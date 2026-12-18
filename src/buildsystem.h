#pragma once

#include "theme.h"

#include <QWidget>
#include <QPlainTextEdit>
#include <QProcess>
#include <QLineEdit>
#include <QComboBox>
#include <QTreeWidget>
#include <QSettings>

struct BuildConfig {
    QString name;
    QString command;
    QString workingDir;
    QString filePattern;     // e.g. "*.cpp"
    QString outputPattern;   // Regex to parse errors
    bool saveBeforeBuild = true;
};

struct BuildError {
    QString file;
    int line = 0;
    int column = 0;
    QString message;
    QString type; // error, warning, info
};

class BuildPanel : public QWidget
{
    Q_OBJECT
public:
    explicit BuildPanel(QWidget *parent = nullptr);
    ~BuildPanel() override;

    void setProjectRoot(const QString &path);
    void setCurrentFile(const QString &path, const QString &language);
    void startBuild();
    void applyTheme(const Theme &theme);

signals:
    void openFileAt(const QString &path, int line, int column);
    void buildRequested();

private:
    void setupUi();
    void loadConfigs();
    void saveConfigs();
    void addDefaultConfigs();
    void saveCurrentConfig();
    void loadConfig(const QString &name);
    void stopBuild();
    void onProcessOutput();
    void onProcessError();
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);
    void parseOutput(const QString &output);
    void addError(const BuildError &error);
    void clearErrors();

    QComboBox *m_configCombo = nullptr;
    QLineEdit *m_command = nullptr;
    QLineEdit *m_workingDir = nullptr;
    QLineEdit *m_filePattern = nullptr;
    QToolButton *m_buildBtn = nullptr;
    QToolButton *m_stopBtn = nullptr;
    QToolButton *m_configBtn = nullptr;
    QPlainTextEdit *m_output = nullptr;
    QTreeWidget *m_errors = nullptr;

    QString m_projectRoot;
    QString m_currentFile;
    QString m_currentLanguage;
    QProcess *m_process = nullptr;
    QList<BuildConfig> m_configs;
    BuildConfig m_currentConfig;
    QColor m_errorColor;
    QColor m_warningColor;
    QColor m_infoColor;
};
