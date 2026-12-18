#pragma once

#include <QSplitter>
#include <QTabWidget>
#include <QList>
#include <QMap>

class Editor;

enum class SplitLayout {
    Single,
    TwoColumns,
    ThreeColumns,
    TwoRows,
    Grid2x2
};

struct SplitPane {
    QWidget *widget = nullptr;
    QTabWidget *tabs = nullptr;
    QList<Editor *> editors;
    int activeEditorIndex = -1;
};

class SplitView : public QSplitter
{
    Q_OBJECT
public:
    explicit SplitView(QWidget *parent = nullptr);
    ~SplitView() override;

    void setLayout(SplitLayout layout);
    SplitLayout currentLayout() const { return m_layout; }

    Editor *createEditor();
    Editor *currentEditor() const;
    int paneCount() const { return m_panes.size(); }
    QWidget *paneWidget(int index) const;
    QTabWidget *paneTabs(int index) const;
    int paneOfEditor(Editor *editor) const;

    void moveEditorToPane(Editor *editor, int targetPane);
    void cloneEditorToPane(Editor *editor, int targetPane);
    void closePane(int index);
    void setActivePane(int index);

signals:
    void editorCreated(Editor *editor);
    void editorActivated(Editor *editor);
    void layoutChanged(SplitLayout layout);

private:
    void setupSingle();
    void setupTwoColumns();
    void setupThreeColumns();
    void setupTwoRows();
    void setupGrid2x2();
    void clearPanes();
    QTabWidget *createTabWidget();
    void addEditorToPane(Editor *editor, int paneIndex);
    void removeEditorFromPane(Editor *editor, int paneIndex);
    void updatePaneTitles();

    SplitLayout m_layout = SplitLayout::Single;
    QList<SplitPane> m_panes;
    QMap<Editor *, int> m_editorToPane; // editor -> pane index
};
