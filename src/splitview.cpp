#include "splitview.h"

#include "editor.h"
#include "translator.h"

#include <QAction>
#include <QFileInfo>
#include <QMenu>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>

SplitView::SplitView(QWidget *parent)
    : QSplitter(parent)
{
    setObjectName(QStringLiteral("SplitView"));
    setChildrenCollapsible(false);
    setHandleWidth(2);
    setupSingle();
}

SplitView::~SplitView() = default;

void SplitView::setLayout(SplitLayout layout)
{
    if (m_layout == layout)
        return;

    m_layout = layout;
    clearPanes();

    switch (layout) {
    case SplitLayout::Single: setupSingle(); break;
    case SplitLayout::TwoColumns: setupTwoColumns(); break;
    case SplitLayout::ThreeColumns: setupThreeColumns(); break;
    case SplitLayout::TwoRows: setupTwoRows(); break;
    case SplitLayout::Grid2x2: setupGrid2x2(); break;
    }

    emit layoutChanged(layout);
}

void SplitView::clearPanes()
{
    for (SplitPane &pane : m_panes) {
        if (pane.tabs) {
            pane.tabs->deleteLater();
            pane.tabs = nullptr;
        }
        if (pane.widget) {
            pane.widget->deleteLater();
            pane.widget = nullptr;
        }
    }
    m_panes.clear();
    m_editorToPane.clear();
}

QTabWidget *SplitView::createTabWidget()
{
    auto *tabs = new QTabWidget(this);
    tabs->setDocumentMode(true);
    tabs->setMovable(true);
    tabs->setTabsClosable(true);
    tabs->setElideMode(Qt::ElideRight);
    tabs->tabBar()->setExpanding(false);
    tabs->tabBar()->setDrawBase(false);
    tabs->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);

    connect(tabs, &QTabWidget::currentChanged, this, [this, tabs](int idx) {
        if (idx >= 0 && idx < tabs->count()) {
            Editor *e = qobject_cast<Editor *>(tabs->widget(idx));
            if (e) {
                // Find which pane this tab widget belongs to
                for (int i = 0; i < m_panes.size(); ++i) {
                    if (m_panes[i].tabs == tabs) {
                        m_panes[i].activeEditorIndex = idx;
                        emit editorActivated(e);
                        break;
                    }
                }
            }
        }
    });

    connect(tabs, &QTabWidget::tabCloseRequested, this, [this, tabs](int idx) {
        Editor *e = qobject_cast<Editor *>(tabs->widget(idx));
        if (e) {
            // Find pane and remove
            for (int i = 0; i < m_panes.size(); ++i) {
                if (m_panes[i].tabs == tabs) {
                    removeEditorFromPane(e, i);
                    break;
                }
            }
            e->deleteLater();
        }
    });

    connect(tabs->tabBar(), &QWidget::customContextMenuRequested, this, [this, tabs](const QPoint &pos) {
        int idx = tabs->tabBar()->tabAt(pos);
        if (idx < 0)
            return;
        Editor *e = qobject_cast<Editor *>(tabs->widget(idx));
        if (!e)
            return;

        QMenu menu(this);
        auto *moveTo = menu.addMenu(TR("Move to Pane"));
        for (int i = 0; i < m_panes.size(); ++i) {
            if (m_panes[i].tabs != tabs) {
                auto *act = moveTo->addAction(TR("Pane %1").arg(i + 1));
                connect(act, &QAction::triggered, this, [this, e, i] {
                    moveEditorToPane(e, i);
                });
            }
        }
        auto *clone = menu.addAction(TR("Clone to Other Pane"));
        connect(clone, &QAction::triggered, this, [this, e] {
            for (int i = 0; i < m_panes.size(); ++i) {
                if (!m_panes[i].editors.contains(e)) {
                    cloneEditorToPane(e, i);
                    break;
                }
            }
        });
        menu.exec(tabs->tabBar()->mapToGlobal(pos));
    });

    return tabs;
}

void SplitView::setupSingle()
{
    SplitPane pane;
    pane.widget = new QWidget(this);
    auto *layout = new QVBoxLayout(pane.widget);
    layout->setContentsMargins(0, 0, 0, 0);
    pane.tabs = createTabWidget();
    layout->addWidget(pane.tabs);
    addWidget(pane.widget);
    m_panes.append(pane);
}

void SplitView::setupTwoColumns()
{
    setOrientation(Qt::Horizontal);
    for (int i = 0; i < 2; ++i) {
        SplitPane pane;
        pane.widget = new QWidget(this);
        auto *layout = new QVBoxLayout(pane.widget);
        layout->setContentsMargins(0, 0, 0, 0);
        pane.tabs = createTabWidget();
        layout->addWidget(pane.tabs);
        addWidget(pane.widget);
        m_panes.append(pane);
    }
    setSizes({width() / 2, width() / 2});
}

void SplitView::setupThreeColumns()
{
    setOrientation(Qt::Horizontal);
    for (int i = 0; i < 3; ++i) {
        SplitPane pane;
        pane.widget = new QWidget(this);
        auto *layout = new QVBoxLayout(pane.widget);
        layout->setContentsMargins(0, 0, 0, 0);
        pane.tabs = createTabWidget();
        layout->addWidget(pane.tabs);
        addWidget(pane.widget);
        m_panes.append(pane);
    }
    int w = width() / 3;
    setSizes({w, w, w});
}

void SplitView::setupTwoRows()
{
    setOrientation(Qt::Vertical);
    for (int i = 0; i < 2; ++i) {
        SplitPane pane;
        pane.widget = new QWidget(this);
        auto *layout = new QVBoxLayout(pane.widget);
        layout->setContentsMargins(0, 0, 0, 0);
        pane.tabs = createTabWidget();
        layout->addWidget(pane.tabs);
        addWidget(pane.widget);
        m_panes.append(pane);
    }
    setSizes({height() / 2, height() / 2});
}

void SplitView::setupGrid2x2()
{
    // Create a nested splitter: horizontal with two vertical splitters
    auto *topSplitter = new QSplitter(Qt::Horizontal, this);
    auto *bottomSplitter = new QSplitter(Qt::Horizontal, this);

    for (int i = 0; i < 2; ++i) {
        SplitPane pane;
        pane.widget = new QWidget(this);
        auto *layout = new QVBoxLayout(pane.widget);
        layout->setContentsMargins(0, 0, 0, 0);
        pane.tabs = createTabWidget();
        layout->addWidget(pane.tabs);
        topSplitter->addWidget(pane.widget);
        m_panes.append(pane);
    }

    for (int i = 0; i < 2; ++i) {
        SplitPane pane;
        pane.widget = new QWidget(this);
        auto *layout = new QVBoxLayout(pane.widget);
        layout->setContentsMargins(0, 0, 0, 0);
        pane.tabs = createTabWidget();
        layout->addWidget(pane.tabs);
        bottomSplitter->addWidget(pane.widget);
        m_panes.append(pane);
    }

    auto *mainSplitter = new QSplitter(Qt::Vertical, this);
    mainSplitter->addWidget(topSplitter);
    mainSplitter->addWidget(bottomSplitter);
    mainSplitter->setSizes({height() / 2, height() / 2});
    topSplitter->setSizes({width() / 2, width() / 2});
    bottomSplitter->setSizes({width() / 2, width() / 2});
    addWidget(mainSplitter);
}

Editor *SplitView::createEditor()
{
    auto *editor = new Editor;
    connect(editor, &Editor::zoomRequested, this, [](int) {});
    addEditorToPane(editor, 0);
    return editor;
}

void SplitView::addEditorToPane(Editor *editor, int paneIndex)
{
    if (paneIndex < 0 || paneIndex >= m_panes.size())
        return;

    SplitPane &pane = m_panes[paneIndex];
    pane.editors.append(editor);
    m_editorToPane[editor] = paneIndex;

    int tabIdx = pane.tabs->addTab(editor, QString());
    pane.tabs->setCurrentIndex(tabIdx);
    pane.activeEditorIndex = tabIdx;

    // Update tab title
    QString name = editor->filePath.isEmpty()
        ? TR("Untitled %1").arg(editor->untitledIndex)
        : QFileInfo(editor->filePath).fileName();
    if (editor->document()->isModified())
        name.prepend(QStringLiteral("\u25CF "));
    pane.tabs->setTabText(tabIdx, name);
    pane.tabs->setTabToolTip(tabIdx, editor->filePath.isEmpty() ? name : editor->filePath);

    connect(editor->document(), &QTextDocument::modificationChanged, this, [this, editor, paneIndex](bool mod) {
        if (paneIndex < 0 || paneIndex >= m_panes.size())
            return;
        SplitPane &pane = m_panes[paneIndex];
        int idx = pane.tabs->indexOf(editor);
        if (idx >= 0) {
            QString name = editor->filePath.isEmpty()
                ? TR("Untitled %1").arg(editor->untitledIndex)
                : QFileInfo(editor->filePath).fileName();
            if (mod)
                name.prepend(QStringLiteral("\u25CF "));
            pane.tabs->setTabText(idx, name);
        }
    });

    emit editorCreated(editor);
    emit editorActivated(editor);
}

void SplitView::removeEditorFromPane(Editor *editor, int paneIndex)
{
    if (paneIndex < 0 || paneIndex >= m_panes.size())
        return;

    SplitPane &pane = m_panes[paneIndex];
    pane.editors.removeAll(editor);
    m_editorToPane.remove(editor);

    int idx = pane.tabs->indexOf(editor);
    if (idx >= 0) {
        pane.tabs->removeTab(idx);
        if (pane.tabs->count() == 0) {
            // Create a new empty editor for this pane
            createEditor();
        }
    }
}

Editor *SplitView::currentEditor() const
{
    for (const SplitPane &pane : m_panes) {
        if (pane.tabs && pane.tabs->currentWidget()) {
            return qobject_cast<Editor *>(pane.tabs->currentWidget());
        }
    }
    return nullptr;
}

int SplitView::paneOfEditor(Editor *editor) const
{
    return m_editorToPane.value(editor, -1);
}

QWidget *SplitView::paneWidget(int index) const
{
    if (index >= 0 && index < m_panes.size())
        return m_panes[index].widget;
    return nullptr;
}

QTabWidget *SplitView::paneTabs(int index) const
{
    if (index >= 0 && index < m_panes.size())
        return m_panes[index].tabs;
    return nullptr;
}

void SplitView::moveEditorToPane(Editor *editor, int targetPane)
{
    if (targetPane < 0 || targetPane >= m_panes.size())
        return;

    int sourcePane = m_editorToPane.value(editor, -1);
    if (sourcePane == targetPane || sourcePane < 0)
        return;

    removeEditorFromPane(editor, sourcePane);
    addEditorToPane(editor, targetPane);
}

void SplitView::cloneEditorToPane(Editor *editor, int targetPane)
{
    if (targetPane < 0 || targetPane >= m_panes.size())
        return;

    // Check if already in target pane
    if (m_panes[targetPane].editors.contains(editor))
        return;

    // Create a new editor with same content
    auto *newEditor = new Editor;
    newEditor->setPlainText(editor->toPlainText());
    newEditor->filePath = editor->filePath;
    newEditor->encoding = editor->encoding;
    newEditor->lineEnding = editor->lineEnding;
    newEditor->setSyntax(editor->syntax());
    newEditor->document()->setModified(editor->document()->isModified());

    addEditorToPane(newEditor, targetPane);
}

void SplitView::closePane(int index)
{
    if (index < 0 || index >= m_panes.size())
        return;

    if (m_panes.size() <= 1)
        return; // Don't close last pane

    // Move editors from this pane to another pane
    int targetPane = (index == 0) ? 1 : 0;
    SplitPane &source = m_panes[index];
    for (Editor *e : source.editors) {
        addEditorToPane(e, targetPane);
    }
    source.editors.clear();

    // Remove from splitter
    if (source.widget) {
        source.widget->deleteLater();
        source.widget = nullptr;
    }
    if (source.tabs) {
        source.tabs->deleteLater();
        source.tabs = nullptr;
    }

    m_panes.removeAt(index);
    m_editorToPane.clear();
    for (int i = 0; i < m_panes.size(); ++i) {
        for (Editor *e : m_panes[i].editors) {
            m_editorToPane[e] = i;
        }
    }
}

void SplitView::setActivePane(int index)
{
    if (index < 0 || index >= m_panes.size())
        return;

    // Set focus to the active editor in this pane
    if (m_panes[index].tabs && m_panes[index].tabs->currentWidget()) {
        m_panes[index].tabs->currentWidget()->setFocus();
    }
}
