#include "preferencesdialog.h"
#include "theme.h"
#include "thememanager.h"
#include "translator.h"
#include "icons.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QFontDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

PreferencesDialog::PreferencesDialog(QWidget *parent)
    : QDialog(parent)
    , m_settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("merdekasoft"), QStringLiteral("bnote"))
{
    setWindowTitle(TR("Preferences"));
    setMinimumSize(600, 500);
    setModal(true);
    setupUi();
    loadSettings();
    applyTheme(themeManager().theme());
}

PreferencesDialog::~PreferencesDialog() = default;

void PreferencesDialog::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_tabs = new QTabWidget(this);
    m_tabs->setDocumentMode(true);

    m_pages[QStringLiteral("editor")] = createEditorPage();
    m_pages[QStringLiteral("appearance")] = createAppearancePage();
    m_pages[QStringLiteral("behavior")] = createBehaviorPage();
    m_pages[QStringLiteral("shortcuts")] = createShortcutsPage();
    m_pages[QStringLiteral("advanced")] = createAdvancedPage();

    m_tabs->addTab(m_pages[QStringLiteral("editor")], TR("Editor"));
    m_tabs->addTab(m_pages[QStringLiteral("appearance")], TR("Appearance"));
    m_tabs->addTab(m_pages[QStringLiteral("behavior")], TR("Behavior"));
    m_tabs->addTab(m_pages[QStringLiteral("shortcuts")], TR("Shortcuts"));
    m_tabs->addTab(m_pages[QStringLiteral("advanced")], TR("Advanced"));

    layout->addWidget(m_tabs);

    // Button box
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        saveSettings();
        applySettings();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, [this] {
        saveSettings();
        applySettings();
    });

    layout->addWidget(buttons);
}

QWidget *PreferencesDialog::createEditorPage()
{
    auto *page = new QWidget;
    auto *layout = new QFormLayout(page);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);
    layout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);

    // Font
    auto *fontBtn = new QPushButton(TR("Choose Font..."));
    auto *fontLabel = new QLabel;
    fontLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    connect(fontBtn, &QPushButton::clicked, this, [this, fontLabel] {
        bool ok;
        QFont font = QFontDialog::getFont(&ok, QFont(fontFamily(), fontSize()), this, TR("Editor Font"), QFontDialog::MonospacedFonts);
        if (ok) {
            m_settings.setValue(QStringLiteral("fontFamily"), font.family());
            m_settings.setValue(QStringLiteral("fontSize"), font.pointSize() > 0 ? font.pointSize() : fontSize());
            fontLabel->setText(QStringLiteral("%1, %2pt").arg(font.family()).arg(font.pointSize()));
        }
    });
    layout->addRow(TR("Font:"), fontBtn);
    fontLabel->setObjectName(QStringLiteral("fontPreview"));
    layout->addRow(QString(), fontLabel);

    // Tab width
    auto *tabWidthSpin = new QSpinBox;
    tabWidthSpin->setRange(1, 16);
    tabWidthSpin->setValue(tabWidth());
    tabWidthSpin->setObjectName(QStringLiteral("tabWidth"));
    layout->addRow(TR("Tab Width:"), tabWidthSpin);

    // Insert spaces
    auto *insertSpacesCheck = new QCheckBox(TR("Insert Spaces Instead of Tabs"));
    insertSpacesCheck->setChecked(insertSpaces());
    insertSpacesCheck->setObjectName(QStringLiteral("insertSpaces"));
    layout->addRow(QString(), insertSpacesCheck);

    // Auto indent
    auto *autoIndentCheck = new QCheckBox(TR("Auto Indent"));
    autoIndentCheck->setChecked(autoIndent());
    autoIndentCheck->setObjectName(QStringLiteral("autoIndent"));
    layout->addRow(QString(), autoIndentCheck);

    // Line numbers
    auto *lineNumbersCheck = new QCheckBox(TR("Show Line Numbers"));
    lineNumbersCheck->setChecked(lineNumbers());
    lineNumbersCheck->setObjectName(QStringLiteral("lineNumbers"));
    layout->addRow(QString(), lineNumbersCheck);

    // Highlight current line
    auto *highlightLineCheck = new QCheckBox(TR("Highlight Current Line"));
    highlightLineCheck->setChecked(highlightLine());
    highlightLineCheck->setObjectName(QStringLiteral("highlightLine"));
    layout->addRow(QString(), highlightLineCheck);

    // Word wrap
    auto *wordWrapCheck = new QCheckBox(TR("Word Wrap"));
    wordWrapCheck->setChecked(wordWrap());
    wordWrapCheck->setObjectName(QStringLiteral("wordWrap"));
    layout->addRow(QString(), wordWrapCheck);

    // Visible whitespace
    auto *visibleWhitespaceCheck = new QCheckBox(TR("Show Whitespace Characters"));
    visibleWhitespaceCheck->setChecked(visibleWhitespace());
    visibleWhitespaceCheck->setObjectName(QStringLiteral("visibleWhitespace"));
    layout->addRow(QString(), visibleWhitespaceCheck);

    // Code folding
    auto *codeFoldingCheck = new QCheckBox(TR("Enable Code Folding"));
    codeFoldingCheck->setChecked(codeFolding());
    codeFoldingCheck->setObjectName(QStringLiteral("codeFolding"));
    layout->addRow(QString(), codeFoldingCheck);

    // Rulers
    auto *rulersCheck = new QCheckBox(TR("Show Rulers"));
    rulersCheck->setChecked(rulersEnabled());
    rulersCheck->setObjectName(QStringLiteral("rulersEnabled"));
    layout->addRow(QString(), rulersCheck);

    auto *rulerColumnsEdit = new QLineEdit;
    rulerColumnsEdit->setPlaceholderText(TR("Column numbers separated by commas (e.g. 80, 120)"));
    rulerColumnsEdit->setObjectName(QStringLiteral("rulerColumns"));
    QStringList cols;
    for (int c : rulerColumns())
        cols << QString::number(c);
    rulerColumnsEdit->setText(cols.join(QLatin1Char(',')));
    layout->addRow(TR("Ruler Columns:"), rulerColumnsEdit);

    // Minimap
    auto *minimapCheck = new QCheckBox(TR("Show Minimap"));
    minimapCheck->setChecked(minimapEnabled());
    minimapCheck->setObjectName(QStringLiteral("minimapEnabled"));
    layout->addRow(QString(), minimapCheck);

    return page;
}

QWidget *PreferencesDialog::createAppearancePage()
{
    auto *page = new QWidget;
    auto *layout = new QFormLayout(page);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);

    // Theme
    auto *themeCombo = new QComboBox;
    themeCombo->addItems({TR("System"), TR("Light"), TR("Dark")});
    const QString themeMode = m_settings.value("theme/mode", "System").toString();
    themeCombo->setCurrentText(themeMode);
    themeCombo->setObjectName(QStringLiteral("theme"));
    connect(themeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        ThemeManager::Mode mode = ThemeManager::Mode::System;
        if (index == 1) mode = ThemeManager::Mode::Light;
        else if (index == 2) mode = ThemeManager::Mode::Dark;
        themeManager().setMode(mode);
    });
    layout->addRow(TR("Theme:"), themeCombo);

    // Language
    auto *langCombo = new QComboBox;
    langCombo->addItem(TR("English"), QVariant::fromValue(Tr::Lang::English));
    langCombo->addItem(TR("Bahasa Indonesia"), QVariant::fromValue(Tr::Lang::Indonesian));
    langCombo->addItem(TR("Basa Sunda"), QVariant::fromValue(Tr::Lang::Sundanese));
    langCombo->addItem(TR("Basa Jawa"), QVariant::fromValue(Tr::Lang::Javanese));
    langCombo->addItem(TR("العربية"), QVariant::fromValue(Tr::Lang::Arabic));
    langCombo->addItem(TR("日本語"), QVariant::fromValue(Tr::Lang::Japanese));
    langCombo->addItem(TR("中文（简体）"), QVariant::fromValue(Tr::Lang::Chinese));
    langCombo->setCurrentIndex(static_cast<int>(language()));
    langCombo->setObjectName(QStringLiteral("language"));
    layout->addRow(TR("Language:"), langCombo);

    return page;
}

QWidget *PreferencesDialog::createBehaviorPage()
{
    auto *page = new QWidget;
    auto *layout = new QFormLayout(page);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);

    // Auto-close brackets
    auto *autoCloseCheck = new QCheckBox(TR("Auto-close Brackets and Quotes"));
    autoCloseCheck->setChecked(true);
    autoCloseCheck->setObjectName(QStringLiteral("autoCloseBrackets"));
    layout->addRow(QString(), autoCloseCheck);

    // Bracket matching
    auto *bracketMatchCheck = new QCheckBox(TR("Highlight Matching Brackets"));
    bracketMatchCheck->setChecked(true);
    bracketMatchCheck->setObjectName(QStringLiteral("bracketMatching"));
    layout->addRow(QString(), bracketMatchCheck);

    // Hot exit
    auto *hotExitCheck = new QCheckBox(TR("Hot Exit (restore unsaved files on startup)"));
    hotExitCheck->setChecked(true);
    hotExitCheck->setObjectName(QStringLiteral("hotExit"));
    layout->addRow(QString(), hotExitCheck);

    // Reopen closed tabs
    auto *reopenTabsCheck = new QCheckBox(TR("Reopen Closed Tabs (Ctrl+Shift+T)"));
    reopenTabsCheck->setChecked(true);
    reopenTabsCheck->setObjectName(QStringLiteral("reopenClosedTabs"));
    layout->addRow(QString(), reopenTabsCheck);

    // Middle-click close tab
    auto *middleClickCheck = new QCheckBox(TR("Middle-click to Close Tab"));
    middleClickCheck->setChecked(true);
    middleClickCheck->setObjectName(QStringLiteral("middleClickCloseTab"));
    layout->addRow(QString(), middleClickCheck);

    // Drag and drop tabs
    auto *dragTabsCheck = new QCheckBox(TR("Drag Tabs to Reorder"));
    dragTabsCheck->setChecked(true);
    dragTabsCheck->setObjectName(QStringLiteral("dragTabs"));
    layout->addRow(QString(), dragTabsCheck);

    return page;
}

QWidget *PreferencesDialog::createShortcutsPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(16, 16, 16, 16);

    auto *list = new QListWidget;
    list->setAlternatingRowColors(true);
    list->setObjectName(QStringLiteral("shortcutsList"));
    layout->addWidget(list);

    // Populate with all actions - simplified, just use known shortcuts
    for (auto it = m_shortcuts.constBegin(); it != m_shortcuts.constEnd(); ++it) {
        QString id = it.key();
        QString shortcut = it.value().toString(QKeySequence::NativeText);
        auto *item = new QListWidgetItem(QStringLiteral("%1 — %2").arg(id, shortcut.isEmpty() ? TR("No shortcut") : shortcut));
        item->setData(Qt::UserRole, id);
        list->addItem(item);
    }

    // Double-click to edit
    connect(list, &QListWidget::itemDoubleClicked, this, [this, list](QListWidgetItem *item) {
        QString id = item->data(Qt::UserRole).toString();
        QKeySequence current = m_shortcuts.value(id);
        // Use a dialog instead of static getKeySequence
        QKeySequence newSeq = current; // Would need a custom dialog
        if (!newSeq.isEmpty() && newSeq != current) {
            m_shortcuts[id] = newSeq;
            QStringList parts = item->text().split(QStringLiteral(" — "));
            item->setText(parts.first() + QStringLiteral(" — ") + newSeq.toString(QKeySequence::NativeText));
        }
    });

    // Reset button
    auto *resetBtn = new QPushButton(TR("Reset All to Defaults"));
    layout->addWidget(resetBtn);
    connect(resetBtn, &QPushButton::clicked, this, [this, list] {
        m_shortcuts.clear();
        for (int i = 0; i < list->count(); ++i) {
            QListWidgetItem *item = list->item(i);
            QString id = item->data(Qt::UserRole).toString();
            // Would need a defaults map - simplified
        }
    });

    return page;
}

QWidget *PreferencesDialog::createAdvancedPage()
{
    auto *page = new QWidget;
    auto *layout = new QFormLayout(page);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(12);

    // Max file size
    auto *maxFileSpin = new QSpinBox;
    maxFileSpin->setRange(1, 500);
    maxFileSpin->setSuffix(TR(" MB"));
    maxFileSpin->setValue(100);
    maxFileSpin->setObjectName(QStringLiteral("maxFileSize"));
    layout->addRow(TR("Max File Size:"), maxFileSpin);

    // Session restore
    auto *sessionCheck = new QCheckBox(TR("Restore Session on Startup"));
    sessionCheck->setChecked(true);
    sessionCheck->setObjectName(QStringLiteral("restoreSession"));
    layout->addRow(QString(), sessionCheck);

    // Check for external changes
    auto *extChangesCheck = new QCheckBox(TR("Detect External File Changes"));
    extChangesCheck->setChecked(true);
    extChangesCheck->setObjectName(QStringLiteral("detectExternalChanges"));
    layout->addRow(QString(), extChangesCheck);

    // Line ending detection
    auto *lineEndingCombo = new QComboBox;
    lineEndingCombo->addItems({TR("Auto-detect"), TR("LF (Unix)"), TR("CRLF (Windows)"), TR("CR (Classic Mac)" )});
    lineEndingCombo->setCurrentText(TR("Auto-detect"));
    lineEndingCombo->setObjectName(QStringLiteral("lineEndingDefault"));
    layout->addRow(TR("Default Line Ending:"), lineEndingCombo);

    // Encoding
    auto *encodingCombo = new QComboBox;
    encodingCombo->addItems({TR("UTF-8"), TR("UTF-8 with BOM"), TR("UTF-16 LE"), TR("UTF-16 BE"), TR("ISO-8859-1")});
    encodingCombo->setCurrentText(TR("UTF-8"));
    encodingCombo->setObjectName(QStringLiteral("encodingDefault"));
    layout->addRow(TR("Default Encoding:"), encodingCombo);

    return page;
}

void PreferencesDialog::loadSettings()
{
    // Font
    QString fontFam = m_settings.value(QStringLiteral("fontFamily"), QFontDatabase::systemFont(QFontDatabase::FixedFont).family()).toString();
    int fontSz = m_settings.value(QStringLiteral("fontSize"), 11).toInt();
    QWidget *editorPage = m_pages[QStringLiteral("editor")];
    if (auto *label = editorPage->findChild<QLabel *>(QStringLiteral("fontPreview"))) {
        label->setText(QStringLiteral("%1, %2pt").arg(fontFam).arg(fontSz));
    }
    if (auto *spin = editorPage->findChild<QSpinBox *>(QStringLiteral("tabWidth"))) {
        spin->setValue(m_settings.value(QStringLiteral("tabWidth"), 4).toInt());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("insertSpaces"))) {
        check->setChecked(m_settings.value(QStringLiteral("insertSpaces"), true).toBool());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("autoIndent"))) {
        check->setChecked(m_settings.value(QStringLiteral("autoIndent"), true).toBool());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("lineNumbers"))) {
        check->setChecked(m_settings.value(QStringLiteral("lineNumbers"), true).toBool());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("highlightLine"))) {
        check->setChecked(m_settings.value(QStringLiteral("highlightLine"), true).toBool());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("wordWrap"))) {
        check->setChecked(m_settings.value(QStringLiteral("wordWrap"), false).toBool());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("visibleWhitespace"))) {
        check->setChecked(m_settings.value(QStringLiteral("visibleWhitespace"), false).toBool());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("codeFolding"))) {
        check->setChecked(m_settings.value(QStringLiteral("codeFolding"), true).toBool());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("rulersEnabled"))) {
        check->setChecked(m_settings.value(QStringLiteral("rulersEnabled"), false).toBool());
    }
    if (auto *edit = editorPage->findChild<QLineEdit *>(QStringLiteral("rulerColumns"))) {
        QStringList cols = m_settings.value(QStringLiteral("rulerColumns"), QStringLiteral("80,120")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
        edit->setText(cols.join(QLatin1Char(',')));
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("minimapEnabled"))) {
        check->setChecked(m_settings.value(QStringLiteral("minimapEnabled"), false).toBool());
    }

    // Appearance
    QWidget *appearancePage = m_pages[QStringLiteral("appearance")];
    if (auto *combo = appearancePage->findChild<QComboBox *>(QStringLiteral("theme"))) {
        combo->setCurrentText(m_settings.value(QStringLiteral("theme"), TR("System Theme")).toString());
    }
    if (auto *combo = appearancePage->findChild<QComboBox *>(QStringLiteral("language"))) {
        combo->setCurrentIndex(static_cast<int>(Tr::fromCode(
            m_settings.value(QStringLiteral("language"), QString()).toString(), Tr::detectSystem())));
    }

    // Behavior
    QWidget *behaviorPage = m_pages[QStringLiteral("behavior")];
    for (const char *key : {"autoCloseBrackets", "bracketMatching", "hotExit", "reopenClosedTabs",
                            "middleClickCloseTab", "dragTabs"}) {
        if (auto *check = behaviorPage->findChild<QCheckBox *>(key)) {
            check->setChecked(m_settings.value(key, true).toBool());
        }
    }

    // Shortcuts
    QByteArray scData = m_settings.value(QStringLiteral("shortcuts")).toByteArray();
    if (!scData.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(scData);
        if (doc.isObject()) {
            QJsonObject obj = doc.object();
            for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
                m_shortcuts[it.key()] = QKeySequence(it.value().toString());
            }
        }
    }

    // Advanced
    QWidget *advancedPage = m_pages[QStringLiteral("advanced")];
    if (auto *spin = advancedPage->findChild<QSpinBox *>(QStringLiteral("maxFileSize"))) {
        spin->setValue(m_settings.value(QStringLiteral("maxFileSize"), 100).toInt());
    }
    for (const char *key : {"restoreSession", "detectExternalChanges"}) {
        if (auto *check = advancedPage->findChild<QCheckBox *>(key)) {
            check->setChecked(m_settings.value(key, true).toBool());
        }
    }
    if (auto *combo = advancedPage->findChild<QComboBox *>(QStringLiteral("lineEndingDefault"))) {
        combo->setCurrentText(m_settings.value(QStringLiteral("lineEndingDefault"), TR("Auto-detect")).toString());
    }
    if (auto *combo = advancedPage->findChild<QComboBox *>(QStringLiteral("encodingDefault"))) {
        combo->setCurrentText(m_settings.value(QStringLiteral("encodingDefault"), TR("UTF-8")).toString());
    }
}

void PreferencesDialog::saveSettings()
{
    // Editor
    QWidget *editorPage = m_pages[QStringLiteral("editor")];
    if (auto *spin = editorPage->findChild<QSpinBox *>(QStringLiteral("tabWidth"))) {
        m_settings.setValue(QStringLiteral("tabWidth"), spin->value());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("insertSpaces"))) {
        m_settings.setValue(QStringLiteral("insertSpaces"), check->isChecked());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("autoIndent"))) {
        m_settings.setValue(QStringLiteral("autoIndent"), check->isChecked());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("lineNumbers"))) {
        m_settings.setValue(QStringLiteral("lineNumbers"), check->isChecked());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("highlightLine"))) {
        m_settings.setValue(QStringLiteral("highlightLine"), check->isChecked());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("wordWrap"))) {
        m_settings.setValue(QStringLiteral("wordWrap"), check->isChecked());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("visibleWhitespace"))) {
        m_settings.setValue(QStringLiteral("visibleWhitespace"), check->isChecked());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("codeFolding"))) {
        m_settings.setValue(QStringLiteral("codeFolding"), check->isChecked());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("rulersEnabled"))) {
        m_settings.setValue(QStringLiteral("rulersEnabled"), check->isChecked());
    }
    if (auto *edit = editorPage->findChild<QLineEdit *>(QStringLiteral("rulerColumns"))) {
        m_settings.setValue(QStringLiteral("rulerColumns"), edit->text());
    }
    if (auto *check = editorPage->findChild<QCheckBox *>(QStringLiteral("minimapEnabled"))) {
        m_settings.setValue(QStringLiteral("minimapEnabled"), check->isChecked());
    }

    // Appearance
    QWidget *appearancePage = m_pages[QStringLiteral("appearance")];
    if (auto *combo = appearancePage->findChild<QComboBox *>(QStringLiteral("theme"))) {
        m_settings.setValue(QStringLiteral("theme"), combo->currentText());
    }
    if (auto *combo = appearancePage->findChild<QComboBox *>(QStringLiteral("language"))) {
        Tr::Lang lang = combo->currentData().value<Tr::Lang>();
        m_settings.setValue(QStringLiteral("language"), Tr::code(lang));
    }

    // Behavior
    QWidget *behaviorPage = m_pages[QStringLiteral("behavior")];
    for (const char *key : {"autoCloseBrackets", "bracketMatching", "hotExit", "reopenClosedTabs",
                            "middleClickCloseTab", "dragTabs"}) {
        if (auto *check = behaviorPage->findChild<QCheckBox *>(key)) {
            m_settings.setValue(key, check->isChecked());
        }
    }

    // Shortcuts
    QJsonObject scObj;
    for (auto it = m_shortcuts.constBegin(); it != m_shortcuts.constEnd(); ++it) {
        scObj[it.key()] = it.value().toString(QKeySequence::PortableText);
    }
    QJsonDocument scDoc(scObj);
    m_settings.setValue(QStringLiteral("shortcuts"), scDoc.toJson(QJsonDocument::Compact));

    // Advanced
    QWidget *advancedPage = m_pages[QStringLiteral("advanced")];
    if (auto *spin = advancedPage->findChild<QSpinBox *>(QStringLiteral("maxFileSize"))) {
        m_settings.setValue(QStringLiteral("maxFileSize"), spin->value());
    }
    for (const char *key : {"restoreSession", "detectExternalChanges"}) {
        if (auto *check = advancedPage->findChild<QCheckBox *>(key)) {
            m_settings.setValue(key, check->isChecked());
        }
    }
    if (auto *combo = advancedPage->findChild<QComboBox *>(QStringLiteral("lineEndingDefault"))) {
        m_settings.setValue(QStringLiteral("lineEndingDefault"), combo->currentText());
    }
    if (auto *combo = advancedPage->findChild<QComboBox *>(QStringLiteral("encodingDefault"))) {
        m_settings.setValue(QStringLiteral("encodingDefault"), combo->currentText());
    }

    m_settings.sync();
}

void PreferencesDialog::applySettings()
{
    emit settingsChanged();
}

// Settings accessors
QString PreferencesDialog::fontFamily() const
{
    return m_settings.value(QStringLiteral("fontFamily"), QFontDatabase::systemFont(QFontDatabase::FixedFont).family()).toString();
}

int PreferencesDialog::fontSize() const
{
    return m_settings.value(QStringLiteral("fontSize"), 11).toInt();
}

bool PreferencesDialog::wordWrap() const
{
    return m_settings.value(QStringLiteral("wordWrap"), false).toBool();
}

bool PreferencesDialog::lineNumbers() const
{
    return m_settings.value(QStringLiteral("lineNumbers"), true).toBool();
}

bool PreferencesDialog::highlightLine() const
{
    return m_settings.value(QStringLiteral("highlightLine"), true).toBool();
}

bool PreferencesDialog::insertSpaces() const
{
    return m_settings.value(QStringLiteral("insertSpaces"), true).toBool();
}

bool PreferencesDialog::autoIndent() const
{
    return m_settings.value(QStringLiteral("autoIndent"), true).toBool();
}

int PreferencesDialog::tabWidth() const
{
    return m_settings.value(QStringLiteral("tabWidth"), 4).toInt();
}

bool PreferencesDialog::minimapEnabled() const
{
    return m_settings.value(QStringLiteral("minimapEnabled"), false).toBool();
}

bool PreferencesDialog::rulersEnabled() const
{
    return m_settings.value(QStringLiteral("rulersEnabled"), false).toBool();
}

QList<int> PreferencesDialog::rulerColumns() const
{
    QStringList cols = m_settings.value(QStringLiteral("rulerColumns"), QStringLiteral("80,120")).toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    QList<int> result;
    for (const QString &c : cols) {
        bool ok;
        int v = c.trimmed().toInt(&ok);
        if (ok && v > 0)
            result.append(v);
    }
    return result;
}

bool PreferencesDialog::visibleWhitespace() const
{
    return m_settings.value(QStringLiteral("visibleWhitespace"), false).toBool();
}

bool PreferencesDialog::codeFolding() const
{
    return m_settings.value(QStringLiteral("codeFolding"), true).toBool();
}

QString PreferencesDialog::themeName() const
{
    return m_settings.value(QStringLiteral("theme"), TR("System Theme")).toString();
}

Tr::Lang PreferencesDialog::language() const
{
    return Tr::fromCode(m_settings.value(QStringLiteral("language")).toString(), Tr::detectSystem());
}

QMap<QString, QKeySequence> PreferencesDialog::shortcuts() const
{
    return m_shortcuts;
}

void PreferencesDialog::setShortcut(const QString &actionId, const QKeySequence &shortcut)
{
    m_shortcuts[actionId] = shortcut;
}

void PreferencesDialog::applyTheme(const Theme &theme)
{
    // One shared Theme style sheet covers tabs, buttons, combos, spin boxes,
    // check boxes, lists and labels.
    setPalette(theme.toPalette());
    setStyleSheet(theme.controlStyleSheet());
}
