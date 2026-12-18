#include "buildsystem.h"

#include "translator.h"
#include "icons.h"
#include "thememanager.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

BuildPanel::BuildPanel(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("BuildPanel"));
    setupUi();
    loadConfigs();
    applyTheme(themeManager().theme());
}

BuildPanel::~BuildPanel()
{
    if (m_process && m_process->state() == QProcess::Running) {
        m_process->terminate();
        m_process->waitForFinished(1000);
    }
}

void BuildPanel::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    // Toolbar
    auto *toolbar = new QWidget(this);
    auto *tbLayout = new QHBoxLayout(toolbar);
    tbLayout->setContentsMargins(0, 0, 0, 0);
    tbLayout->setSpacing(4);

    m_configCombo = new QComboBox(toolbar);
    m_configCombo->setMinimumWidth(150);
    tbLayout->addWidget(m_configCombo);

    m_buildBtn = new QToolButton(toolbar);
    m_buildBtn->setIcon(Icons::make(QStringLiteral("plus"), palette().color(QPalette::Text)));
    m_buildBtn->setText(TR("Build"));
    m_buildBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_buildBtn->setToolTip(TR("Build (Ctrl+B)"));
    tbLayout->addWidget(m_buildBtn);

    m_stopBtn = new QToolButton(toolbar);
    m_stopBtn->setIcon(Icons::make(QStringLiteral("close"), palette().color(QPalette::Text)));
    m_stopBtn->setText(TR("Stop"));
    m_stopBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_stopBtn->setToolTip(TR("Stop Build"));
    m_stopBtn->setEnabled(false);
    tbLayout->addWidget(m_stopBtn);

    tbLayout->addStretch();

    m_configBtn = new QToolButton(toolbar);
    m_configBtn->setIcon(Icons::make(QStringLiteral("configure"), palette().color(QPalette::Text)));
    m_configBtn->setText(TR("Config"));
    m_configBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_configBtn->setToolTip(TR("Build Configurations"));
    m_configBtn->setPopupMode(QToolButton::InstantPopup);
    tbLayout->addWidget(m_configBtn);

    layout->addWidget(toolbar);

    // Config editor (hidden by default)
    auto *configEditor = new QWidget(this);
    configEditor->setObjectName(QStringLiteral("ConfigEditor"));
    auto *ceLayout = new QVBoxLayout(configEditor);
    ceLayout->setContentsMargins(0, 8, 0, 0);
    ceLayout->setSpacing(4);

    auto *row1 = new QHBoxLayout;
    row1->addWidget(new QLabel(TR("Command:"), configEditor));
    m_command = new QLineEdit(configEditor);
    m_command->setPlaceholderText(TR("Build command (e.g. g++ -o ${file} ${file_path})"));
    row1->addWidget(m_command, 1);
    ceLayout->addLayout(row1);

    auto *row2 = new QHBoxLayout;
    row2->addWidget(new QLabel(TR("Working Dir:"), configEditor));
    m_workingDir = new QLineEdit(configEditor);
    m_workingDir->setPlaceholderText(TR("Working directory (empty = file directory)"));
    row2->addWidget(m_workingDir, 1);
    ceLayout->addLayout(row2);

    auto *row3 = new QHBoxLayout;
    row3->addWidget(new QLabel(TR("File Pattern:"), configEditor));
    m_filePattern = new QLineEdit(configEditor);
    m_filePattern->setPlaceholderText(TR("File pattern (e.g. *.cpp)"));
    row3->addWidget(m_filePattern, 1);
    ceLayout->addLayout(row3);

    configEditor->hide();
    layout->addWidget(configEditor);

    // Output / Errors tabs
    auto *tabWidget = new QTabWidget(this);
    tabWidget->setDocumentMode(true);

    m_output = new QPlainTextEdit(tabWidget);
    m_output->setReadOnly(true);
    m_output->setMaximumBlockCount(5000);
    m_output->setLineWrapMode(QPlainTextEdit::NoWrap);
    tabWidget->addTab(m_output, TR("Output"));

    m_errors = new QTreeWidget(tabWidget);
    m_errors->setHeaderLabels({TR("File"), TR("Line"), TR("Type"), TR("Message")});
    m_errors->setRootIsDecorated(false);
    m_errors->setAlternatingRowColors(true);
    m_errors->setSelectionMode(QAbstractItemView::SingleSelection);
    m_errors->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_errors->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_errors->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_errors->header()->setSectionResizeMode(3, QHeaderView::Stretch);
    tabWidget->addTab(m_errors, TR("Errors"));

    layout->addWidget(tabWidget, 1);
    setLayout(layout);

    // Config menu
    auto *configMenu = new QMenu(this);
    m_configBtn->setMenu(configMenu);

    auto *newConfig = configMenu->addAction(TR("New Configuration"));
    connect(newConfig, &QAction::triggered, this, [this] {
        bool ok;
        QString name = QInputDialog::getText(this, TR("New Build Config"), TR("Name:"), QLineEdit::Normal, QString(), &ok);
        if (ok && !name.isEmpty()) {
            BuildConfig cfg;
            cfg.name = name;
            m_configs.append(cfg);
            m_configCombo->addItem(name);
            m_configCombo->setCurrentText(name);
            saveConfigs();
        }
    });

    auto *deleteConfig = configMenu->addAction(TR("Delete Configuration"));
    connect(deleteConfig, &QAction::triggered, this, [this] {
        QString name = m_configCombo->currentText();
        if (name.isEmpty())
            return;
        if (QMessageBox::question(this, TR("Delete Config"), TR("Delete configuration \u201c%1\u201d?").arg(name),
                                  QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
            for (int i = 0; i < m_configs.size(); ++i) {
                if (m_configs[i].name == name) {
                    m_configs.removeAt(i);
                    m_configCombo->removeItem(m_configCombo->findText(name));
                    saveConfigs();
                    break;
                }
            }
        }
    });

    configMenu->addSeparator();
    auto *saveConfig = configMenu->addAction(TR("Save Configuration"));
    connect(saveConfig, &QAction::triggered, this, [this] {
        saveCurrentConfig();
        QMessageBox::information(this, TR("Saved"), TR("Configuration saved."));
    });

    // Connections
    connect(m_configCombo, QOverload<const QString &>::of(&QComboBox::currentTextChanged),
            this, [this](const QString &name) { loadConfig(name); });
    connect(m_buildBtn, &QToolButton::clicked, this, &BuildPanel::startBuild);
    connect(m_stopBtn, &QToolButton::clicked, this, &BuildPanel::stopBuild);
    connect(m_errors, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) {
        QString file = item->text(0);
        int line = item->text(1).toInt();
        if (!file.isEmpty() && line > 0) {
            emit openFileAt(file, line, 0);
        }
    });

    m_process = new QProcess(this);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &BuildPanel::onProcessOutput);
    connect(m_process, &QProcess::readyReadStandardError, this, &BuildPanel::onProcessError);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &BuildPanel::onProcessFinished);
}

void BuildPanel::setProjectRoot(const QString &path)
{
    m_projectRoot = path;
    // Update default working dir
    if (m_workingDir->text().isEmpty()) {
        m_workingDir->setText(path);
    }
}

void BuildPanel::setCurrentFile(const QString &path, const QString &language)
{
    m_currentFile = path;
    m_currentLanguage = language;

    // Auto-select config based on file type
    for (const BuildConfig &cfg : m_configs) {
        if (cfg.filePattern.contains(language, Qt::CaseInsensitive) ||
            cfg.filePattern.contains(QFileInfo(path).suffix(), Qt::CaseInsensitive)) {
            m_configCombo->setCurrentText(cfg.name);
            break;
        }
    }
}

void BuildPanel::loadConfigs()
{
    QSettings settings;
    QByteArray data = settings.value(QStringLiteral("buildConfigs")).toByteArray();
    if (data.isEmpty()) {
        // Add default configs
        addDefaultConfigs();
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull() || !doc.isArray())
        return;

    QJsonArray arr = doc.array();
    m_configs.clear();
    m_configCombo->clear();

    for (const QJsonValue &val : arr) {
        QJsonObject obj = val.toObject();
        BuildConfig cfg;
        cfg.name = obj["name"].toString();
        cfg.command = obj["command"].toString();
        cfg.workingDir = obj["workingDir"].toString();
        cfg.filePattern = obj["filePattern"].toString();
        cfg.outputPattern = obj["outputPattern"].toString();
        cfg.saveBeforeBuild = obj["saveBeforeBuild"].toBool(true);
        m_configs.append(cfg);
        m_configCombo->addItem(cfg.name);
    }

    if (m_configCombo->count() > 0)
        m_configCombo->setCurrentIndex(0);
}

void BuildPanel::addDefaultConfigs()
{
    BuildConfig cpp;
    cpp.name = TR("C++ (g++)");
    cpp.command = QStringLiteral("g++ -std=c++17 -O2 -Wall -o \"${file_base}\" \"${file}\"");
    cpp.filePattern = QStringLiteral("*.cpp;*.cc;*.cxx;*.c++");
    cpp.outputPattern = QStringLiteral("^(.*):(\\d+):(\\d+):\\s*(error|warning):\\s*(.*)$");
    m_configs.append(cpp);

    BuildConfig python;
    python.name = TR("Python");
    python.command = QStringLiteral("python3 \"${file}\"");
    python.filePattern = QStringLiteral("*.py");
    python.outputPattern = QStringLiteral("^\\s*File\\s+\"(.*)\"\\,\\s*line\\s+(\\d+)");
    m_configs.append(python);

    BuildConfig js;
    js.name = TR("Node.js");
    js.command = QStringLiteral("node \"${file}\"");
    js.filePattern = QStringLiteral("*.js;*.mjs");
    m_configs.append(js);

    BuildConfig rs;
    rs.name = TR("Rust (cargo)");
    rs.command = QStringLiteral("cargo run");
    rs.filePattern = QStringLiteral("*.rs");
    m_configs.append(rs);

    BuildConfig go;
    go.name = TR("Go");
    go.command = QStringLiteral("go run \"${file}\"");
    go.filePattern = QStringLiteral("*.go");
    m_configs.append(go);

    BuildConfig sh;
    sh.name = TR("Shell");
    sh.command = QStringLiteral("bash \"${file}\"");
    sh.filePattern = QStringLiteral("*.sh;*.bash");
    m_configs.append(sh);

    for (const BuildConfig &cfg : m_configs)
        m_configCombo->addItem(cfg.name);

    if (m_configCombo->count() > 0)
        m_configCombo->setCurrentIndex(0);

    saveConfigs();
}

void BuildPanel::saveConfigs()
{
    QJsonArray arr;
    for (const BuildConfig &cfg : m_configs) {
        QJsonObject obj;
        obj["name"] = cfg.name;
        obj["command"] = cfg.command;
        obj["workingDir"] = cfg.workingDir;
        obj["filePattern"] = cfg.filePattern;
        obj["outputPattern"] = cfg.outputPattern;
        obj["saveBeforeBuild"] = cfg.saveBeforeBuild;
        arr.append(obj);
    }

    QJsonDocument doc(arr);
    QSettings settings;
    settings.setValue(QStringLiteral("buildConfigs"), doc.toJson(QJsonDocument::Compact));
}

void BuildPanel::saveCurrentConfig()
{
    QString name = m_configCombo->currentText();
    for (BuildConfig &cfg : m_configs) {
        if (cfg.name == name) {
            cfg.command = m_command->text();
            cfg.workingDir = m_workingDir->text();
            cfg.filePattern = m_filePattern->text();
            saveConfigs();
            return;
        }
    }
}

void BuildPanel::loadConfig(const QString &name)
{
    for (const BuildConfig &cfg : m_configs) {
        if (cfg.name == name) {
            m_currentConfig = cfg;
            m_command->setText(cfg.command);
            m_workingDir->setText(cfg.workingDir);
            m_filePattern->setText(cfg.filePattern);
            return;
        }
    }
}

void BuildPanel::startBuild()
{
    if (m_process->state() == QProcess::Running)
        return;

    QString name = m_configCombo->currentText();
    if (name.isEmpty())
        return;

    // Save current file if needed
    // (MainWindow would handle this)

    clearErrors();
    m_output->clear();

    QString cmd = m_currentConfig.command;
    QString workDir = m_currentConfig.workingDir.isEmpty() ?
        QFileInfo(m_currentFile).absolutePath() : m_currentConfig.workingDir;

    // Replace variables
    QFileInfo fi(m_currentFile);
    cmd.replace(QStringLiteral("${file}"), fi.absoluteFilePath());
    cmd.replace(QStringLiteral("${file_path}"), fi.absolutePath());
    cmd.replace(QStringLiteral("${file_name}"), fi.fileName());
    cmd.replace(QStringLiteral("${file_base}"), fi.baseName());
    cmd.replace(QStringLiteral("${file_ext}"), fi.suffix());
    cmd.replace(QStringLiteral("${project_root}"), m_projectRoot);

    m_output->appendPlainText(TR("$ %1").arg(cmd));
    m_output->appendPlainText(QString());

    m_buildBtn->setEnabled(false);
    m_stopBtn->setEnabled(true);

    m_process->setWorkingDirectory(workDir);
    m_process->start(QCoreApplication::applicationDirPath() + "/sh", QStringList() << "-c" << cmd);
    // Or use shell directly
    m_process->start("sh", QStringList() << "-c" << cmd);
}

void BuildPanel::stopBuild()
{
    if (m_process->state() == QProcess::Running) {
        m_process->terminate();
        if (!m_process->waitForFinished(2000)) {
            m_process->kill();
            m_process->waitForFinished(1000);
        }
    }
}

void BuildPanel::onProcessOutput()
{
    QString output = QString::fromUtf8(m_process->readAllStandardOutput());
    m_output->appendPlainText(output);
    parseOutput(output);
}

void BuildPanel::onProcessError()
{
    QString output = QString::fromUtf8(m_process->readAllStandardError());
    m_output->appendPlainText(output);
    parseOutput(output);
}

void BuildPanel::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    m_buildBtn->setEnabled(true);
    m_stopBtn->setEnabled(false);

    QString msg;
    if (status == QProcess::CrashExit) {
        msg = TR("Build crashed (exit code %1)").arg(exitCode);
    } else if (exitCode == 0) {
        msg = TR("Build successful");
    } else {
        msg = TR("Build failed (exit code %1)").arg(exitCode);
    }
    m_output->appendPlainText(QString());
    m_output->appendPlainText(QStringLiteral("--- ") + msg + QStringLiteral(" ---"));

    if (m_errors->topLevelItemCount() > 0) {
        m_errors->setCurrentItem(m_errors->topLevelItem(0));
    }
}

void BuildPanel::parseOutput(const QString &output)
{
    if (m_currentConfig.outputPattern.isEmpty())
        return;

    QRegularExpression re(m_currentConfig.outputPattern);
    if (!re.isValid())
        return;

    QStringList lines = output.split(QChar::ParagraphSeparator);
    for (const QString &line : lines) {
        QRegularExpressionMatch match = re.match(line);
        if (match.hasMatch()) {
            BuildError err;
            // Try to extract file, line, column, type, message
            if (match.lastCapturedIndex() >= 4) {
                err.file = match.captured(1);
                err.line = match.captured(2).toInt();
                err.column = match.captured(3).toInt();
                err.type = match.captured(4).toLower();
                err.message = match.captured(5);
            } else if (match.lastCapturedIndex() >= 2) {
                err.file = match.captured(1);
                err.line = match.captured(2).toInt();
                err.type = "error";
                err.message = line;
            }
            addError(err);
        }
    }
}

void BuildPanel::addError(const BuildError &error)
{
    QTreeWidgetItem *item = new QTreeWidgetItem(m_errors);
    item->setText(0, error.file);
    item->setText(1, QString::number(error.line));
    item->setText(2, error.type);
    item->setText(3, error.message);

    // Color by type
    QColor color;
    if (error.type == QStringLiteral("error"))
        color = m_errorColor;
    else if (error.type == QStringLiteral("warning"))
        color = m_warningColor;
    else
        color = m_infoColor;

    for (int i = 0; i < 4; ++i) {
        item->setForeground(i, QBrush(color));
    }

    m_errors->addTopLevelItem(item);
}

void BuildPanel::clearErrors()
{
    m_errors->clear();
}

void BuildPanel::applyTheme(const Theme &theme)
{
    setStyleSheet(theme.controlStyleSheet());

    const QColor iconColor = theme.onSurfaceVariant;
    m_buildBtn->setIcon(Icons::make("plus", iconColor));
    m_stopBtn->setIcon(Icons::make("close", iconColor));
    m_configBtn->setIcon(Icons::make("configure", iconColor));

    // Error row colours come from the theme.
    m_errorColor = theme.error;
    m_warningColor = theme.warning;
    m_infoColor = theme.primary;
}
