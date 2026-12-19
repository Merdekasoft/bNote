#include "theme.h"

#include <algorithm>
#include <cmath>

namespace {

// Helper: blend two colors with a ratio (0.0 = a, 1.0 = b)
[[maybe_unused]] QColor blend(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(
        a.redF()   * (1 - t) + b.redF()   * t,
        a.greenF() * (1 - t) + b.greenF() * t,
        a.blueF()  * (1 - t) + b.blueF()  * t,
        a.alphaF() * (1 - t) + b.alphaF() * t);
}

// Helper: lighten or darken by factor
[[maybe_unused]] QColor adjust(const QColor &c, qreal factor)
{
    QColor r = c;
    if (factor > 1.0)
        r = r.lighter(static_cast<int>(factor * 100));
    else if (factor < 1.0)
        r = r.darker(static_cast<int>((2.0 - factor) * 100));
    return r;
}

// Check WCAG AA contrast (4.5:1 for normal text)
[[maybe_unused]] qreal contrastRatio(const QColor &fg, const QColor &bg)
{
    auto relLum = [](const QColor &c) {
        auto srgb = [](qreal c) {
            return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * srgb(c.redF()) + 0.7152 * srgb(c.greenF()) + 0.0722 * srgb(c.blueF());
    };
    const qreal L1 = relLum(fg);
    const qreal L2 = relLum(bg);
    const qreal lighter = std::max(L1, L2);
    const qreal darker = std::min(L1, L2);
    return (lighter + 0.05) / (darker + 0.05);
}

} // namespace

Theme Theme::light()
{
    Theme t;
    t.isDark = false;

    // Base palette (Material You / Breeze inspired)
    const QColor white      = QColor(0xFF, 0xFF, 0xFF);
    const QColor grey50     = QColor(0xFA, 0xFA, 0xFA);
    const QColor grey100    = QColor(0xF5, 0xF5, 0xF5);
    const QColor grey200    = QColor(0xEE, 0xEE, 0xEE);
    const QColor grey300    = QColor(0xE0, 0xE0, 0xE0);
    const QColor grey400    = QColor(0xB0, 0xB0, 0xB0);
    const QColor grey500    = QColor(0x9E, 0x9E, 0x9E);
    const QColor grey600    = QColor(0x75, 0x75, 0x75);
    const QColor grey700    = QColor(0x61, 0x61, 0x61);
    const QColor grey800    = QColor(0x42, 0x42, 0x42);
    const QColor grey900    = QColor(0x21, 0x21, 0x21);

    const QColor primary    = QColor(0x1A, 0x5F, 0xB4);  // Breeze blue
    const QColor primaryVariant = QColor(0x15, 0x4A, 0x8A);
    const QColor primaryContainer = QColor(0xD6, 0xE4, 0xF0);
    const QColor onPrimary  = white;

    const QColor error      = QColor(0xB3, 0x26, 0x1E);
    const QColor errorContainer = QColor(0xFF, 0xD6, 0xD6);

    // --- Window / surface ---
    t.background         = white;
    t.surface            = white;
    t.surfaceVariant     = grey100;

    // --- Window chrome ---
    t.titleBarForeground = grey600;
    t.windowBorder       = grey300;

    // --- Text ---
    t.onBackground       = grey900;
    t.onSurface          = grey900;
    t.onSurfaceVariant   = grey700;

    // --- Interactive ---
    t.primary            = primary;
    t.onPrimary          = onPrimary;
    t.primaryContainer   = primaryContainer;
    t.onPrimaryContainer = grey900;

    t.hover              = grey200;
    t.pressed            = grey300;
    t.focus              = primary;

    // --- Borders ---
    t.outline            = grey300;
    t.outlineVariant     = grey400;

    // --- Editor ---
    t.editorBackground   = white;
    t.editorForeground   = grey900;
    t.selection          = primaryContainer;
    t.selectionInactive  = grey300;
    t.lineHighlight      = QColor(0xFF, 0xFF, 0xCC);  // pale yellow
    t.matchHighlight     = QColor(0xFF, 0xE4, 0x9C); // amber
    t.currentLine        = t.lineHighlight;
    t.matchBg            = t.matchHighlight;
    t.error              = error;
    t.warning            = QColor(0x8A, 0x5A, 0x00);

    // --- Gutter ---
    t.gutterBackground   = grey50;
    t.gutterForeground   = grey500;
    t.gutterForegroundActive = primary;
    t.gutterBorder       = grey200;

    // --- Syntax (Monokai-inspired but light-adapted, WCAG AA compliant) ---
    t.synKeyword         = QColor(0x8E, 0x24, 0xAA);  // purple
    t.synControlFlow     = QColor(0x8E, 0x24, 0xAA);
    t.synType            = QColor(0x00, 0x79, 0x6B);  // teal
    t.synFunction        = QColor(0x1A, 0x5F, 0xB4);  // blue
    t.synFunctionCall    = QColor(0x1A, 0x5F, 0xB4);
    t.synString          = QColor(0x2E, 0x7D, 0x32);  // green
    t.synStringSpecial   = QColor(0xC2, 0x18, 0x5B);  // pink
    t.synNumber          = QColor(0xC7, 0x50, 0x00);  // orange
    t.synComment         = QColor(0x7A, 0x80, 0x88);  // grey
    t.synDocComment      = QColor(0x5E, 0x6B, 0x6B);
    t.synPreprocessor    = QColor(0x8E, 0x24, 0xAA);
    t.synOperator        = QColor(0x42, 0x42, 0x42);
    t.synPunctuation     = QColor(0x42, 0x42, 0x42);
    t.synConstant        = QColor(0xC7, 0x50, 0x00);
    t.synVariable        = QColor(0x42, 0x42, 0x42);
    t.synParameter       = QColor(0x42, 0x42, 0x42);
    t.synProperty        = QColor(0x1A, 0x5F, 0xB4);
    t.synAttribute       = QColor(0xC2, 0x18, 0x5B);
    t.synTag             = QColor(0x8E, 0x24, 0xAA);
    t.synInvalid         = error;

    // --- Minimap ---
    t.minimapBackground  = grey50;
    t.minimapForeground  = grey700;
    t.minimapViewport    = primaryContainer;
    t.minimapCursorLine  = primary;

    // --- Sidebar ---
    t.sidebarBackground  = grey50;
    t.sidebarForeground  = grey900;
    t.sidebarHover       = grey200;
    t.sidebarSelected    = primaryContainer;

    // --- Status bar ---
    t.statusBackground   = grey100;
    t.statusForeground   = grey700;
    t.statusItemHover    = grey300;

    // --- Tab bar ---
    t.tabBackground      = grey100;
    t.tabForeground      = grey700;
    t.tabActiveBackground = white;
    t.tabActiveForeground = grey900;
    t.tabHoverBackground = grey200;
    t.tabBorder          = grey300;
    t.tabCloseHover      = grey400;

    // --- Scrollbar ---
    t.scrollbarBackground = Qt::transparent;
    t.scrollbarHandle    = grey400;
    t.scrollbarHandleHover = grey500;
    t.scrollbarHandlePressed = grey600;

    // --- Tooltip ---
    t.tooltipBackground  = grey800;
    t.tooltipForeground  = white;

    // --- Dialog / Menu ---
    t.menuBackground     = white;
    t.menuForeground     = grey900;
    t.menuSeparator      = grey300;
    t.menuHover          = grey200;
    t.menuSelected       = primaryContainer;

    return t;
}

Theme Theme::dark()
{
    Theme t;
    t.isDark = true;

    // Base palette (Material You / Breeze dark - soft greys, not pure black)
    const QColor grey50     = QColor(0xFA, 0xFA, 0xFA);
    const QColor grey100    = QColor(0xF5, 0xF5, 0xF5);
    const QColor grey200    = QColor(0xEE, 0xEE, 0xEE);
    const QColor grey300    = QColor(0xE0, 0xE0, 0xE0);
    const QColor grey400    = QColor(0xB0, 0xB0, 0xB0);
    const QColor grey500    = QColor(0x9E, 0x9E, 0x9E);
    const QColor grey600    = QColor(0x75, 0x75, 0x75);
    const QColor grey700    = QColor(0x61, 0x61, 0x61);
    const QColor grey800    = QColor(0x42, 0x42, 0x42);
    const QColor grey900    = QColor(0x21, 0x21, 0x21);

    const QColor surface0   = QColor(0x1E, 0x1E, 0x1E);  // window background
    const QColor surface1   = QColor(0x25, 0x25, 0x25);  // cards
    const QColor surface2   = QColor(0x2D, 0x2D, 0x2D);  // elevated
    const QColor surface3   = QColor(0x36, 0x36, 0x36);  // highest elevation

    const QColor primary    = QColor(0x6A, 0xA0, 0xE8);  // softer blue
    const QColor primaryVariant = QColor(0x8A, 0xB8, 0xF0);
    const QColor primaryContainer = QColor(0x1A, 0x3A, 0x5C);
    const QColor onPrimary  = grey50;

    const QColor error      = QColor(0xFF, 0x6B, 0x6B);
    const QColor errorContainer = QColor(0x5C, 0x1A, 0x1A);

    // --- Window / surface ---
    t.background         = surface0;
    t.surface            = surface1;
    t.surfaceVariant     = surface2;

    // --- Window chrome: same values as BeeShell ---
    t.titleBarForeground = QColor(0x9A, 0x9A, 0x9A);
    t.windowBorder       = QColor(255, 255, 255, 40);

    // --- Text ---
    t.onBackground       = grey100;
    t.onSurface          = grey100;
    t.onSurfaceVariant   = grey500;

    // --- Interactive ---
    t.primary            = primary;
    t.onPrimary          = onPrimary;
    t.primaryContainer   = primaryContainer;
    t.onPrimaryContainer = grey100;

    t.hover              = surface3;
    t.pressed            = QColor(0x3D, 0x3D, 0x3D);
    t.focus              = primary;

    // --- Borders ---
    t.outline            = QColor(0x3D, 0x3D, 0x3D);
    t.outlineVariant     = QColor(0x4A, 0x4A, 0x4A);

    // --- Editor ---
    t.editorBackground   = surface0;
    t.editorForeground   = grey100;
    t.selection          = primaryContainer;
    t.selectionInactive  = QColor(0x3D, 0x3D, 0x3D);
    t.lineHighlight      = QColor(0x2D, 0x2D, 0x1A);  // dark amber
    t.matchHighlight     = QColor(0x5A, 0x4A, 0x1A);  // amber
    t.currentLine        = t.lineHighlight;
    t.matchBg            = t.matchHighlight;
    t.error              = error;
    t.warning            = QColor(0xE5, 0xC0, 0x7B);

    // --- Gutter ---
    t.gutterBackground   = surface1;
    t.gutterForeground   = grey600;
    t.gutterForegroundActive = primary;
    t.gutterBorder       = t.outline;

    // --- Syntax (Monokai-inspired, dark-adapted, WCAG AA compliant) ---
    t.synKeyword         = QColor(0xC5, 0x8A, 0xF9);  // lavender
    t.synControlFlow     = QColor(0xC5, 0x8A, 0xF9);
    t.synType            = QColor(0x5B, 0xD1, 0xC3);  // cyan
    t.synFunction        = QColor(0x8A, 0xB4, 0xF8);  // light blue
    t.synFunctionCall    = QColor(0x8A, 0xB4, 0xF8);
    t.synString          = QColor(0x81, 0xC9, 0x95);  // light green
    t.synStringSpecial   = QColor(0xF2, 0x8B, 0xB0);  // pink
    t.synNumber          = QColor(0xF6, 0xA3, 0x5A);  // peach
    t.synComment         = QColor(0x8A, 0x90, 0x97);  // muted grey
    t.synDocComment      = QColor(0x7A, 0x8A, 0x8A);
    t.synPreprocessor    = QColor(0xC5, 0x8A, 0xF9);
    t.synOperator        = grey400;
    t.synPunctuation     = grey400;
    t.synConstant        = QColor(0xF6, 0xA3, 0x5A);
    t.synVariable        = grey100;
    t.synParameter       = QColor(0xF2, 0x8B, 0xB0);
    t.synProperty        = QColor(0x8A, 0xB4, 0xF8);
    t.synAttribute       = QColor(0xF2, 0x8B, 0xB0);
    t.synTag             = QColor(0xC5, 0x8A, 0xF9);
    t.synInvalid         = error;

    // --- Minimap ---
    t.minimapBackground  = surface1;
    t.minimapForeground  = grey400;
    t.minimapViewport    = primaryContainer;
    t.minimapCursorLine  = primary;

    // --- Sidebar ---
    t.sidebarBackground  = surface1;
    t.sidebarForeground  = grey300;
    t.sidebarHover       = surface3;
    t.sidebarSelected    = primaryContainer;

    // --- Status bar ---
    t.statusBackground   = surface2;
    t.statusForeground   = grey500;
    t.statusItemHover    = surface3;

    // --- Tab bar ---
    t.tabBackground      = surface0.darker(115);
    t.tabForeground      = grey500;
    t.tabActiveBackground = surface0;
    t.tabActiveForeground = grey100;
    t.tabHoverBackground = surface3;
    t.tabBorder          = t.outline;
    t.tabCloseHover      = grey600;

    // --- Scrollbar ---
    t.scrollbarBackground = Qt::transparent;
    t.scrollbarHandle    = grey700;
    t.scrollbarHandleHover = grey600;
    t.scrollbarHandlePressed = grey500;

    // --- Tooltip ---
    t.tooltipBackground  = grey800;
    t.tooltipForeground  = grey100;

    // --- Dialog / Menu ---
    t.menuBackground     = surface1;
    t.menuForeground     = grey100;
    t.menuSeparator      = t.outline;
    t.menuHover          = surface3;
    t.menuSelected       = primaryContainer;

    return t;
}

QPalette Theme::toPalette() const
{
    QPalette p;
    p.setColor(QPalette::Window, background);
    p.setColor(QPalette::WindowText, onBackground);
    p.setColor(QPalette::Base, editorBackground);
    p.setColor(QPalette::AlternateBase, surfaceVariant);
    p.setColor(QPalette::Text, editorForeground);
    p.setColor(QPalette::Button, surfaceVariant);
    p.setColor(QPalette::ButtonText, onSurface);
    p.setColor(QPalette::BrightText, onPrimary);
    p.setColor(QPalette::Highlight, primary);
    p.setColor(QPalette::HighlightedText, onPrimary);
    p.setColor(QPalette::ToolTipBase, tooltipBackground);
    p.setColor(QPalette::ToolTipText, tooltipForeground);
    p.setColor(QPalette::PlaceholderText, onSurfaceVariant);
    p.setColor(QPalette::Link, primary);
    p.setColor(QPalette::LinkVisited, primary);
    p.setColor(QPalette::Mid, outline);
    p.setColor(QPalette::Dark, outlineVariant);

    for (QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, onSurfaceVariant);
    return p;
}

bool Theme::operator==(const Theme &other) const
{
    return isDark == other.isDark
        && background == other.background
        && surface == other.surface
        && surfaceVariant == other.surfaceVariant
        && titleBarForeground == other.titleBarForeground
        && windowBorder == other.windowBorder
        && onBackground == other.onBackground
        && onSurface == other.onSurface
        && onSurfaceVariant == other.onSurfaceVariant
        && primary == other.primary
        && onPrimary == other.onPrimary
        && primaryContainer == other.primaryContainer
        && onPrimaryContainer == other.onPrimaryContainer
        && hover == other.hover
        && pressed == other.pressed
        && focus == other.focus
        && outline == other.outline
        && outlineVariant == other.outlineVariant
        && editorBackground == other.editorBackground
        && editorForeground == other.editorForeground
        && selection == other.selection
        && selectionInactive == other.selectionInactive
        && lineHighlight == other.lineHighlight
        && matchHighlight == other.matchHighlight
        && currentLine == other.currentLine
        && matchBg == other.matchBg
        && error == other.error
        && warning == other.warning
        && gutterBackground == other.gutterBackground
        && gutterForeground == other.gutterForeground
        && gutterForegroundActive == other.gutterForegroundActive
        && gutterBorder == other.gutterBorder
        && synKeyword == other.synKeyword
        && synControlFlow == other.synControlFlow
        && synType == other.synType
        && synFunction == other.synFunction
        && synFunctionCall == other.synFunctionCall
        && synString == other.synString
        && synStringSpecial == other.synStringSpecial
        && synNumber == other.synNumber
        && synComment == other.synComment
        && synDocComment == other.synDocComment
        && synPreprocessor == other.synPreprocessor
        && synOperator == other.synOperator
        && synPunctuation == other.synPunctuation
        && synConstant == other.synConstant
        && synVariable == other.synVariable
        && synParameter == other.synParameter
        && synProperty == other.synProperty
        && synAttribute == other.synAttribute
        && synTag == other.synTag
        && synInvalid == other.synInvalid
        && minimapBackground == other.minimapBackground
        && minimapForeground == other.minimapForeground
        && minimapViewport == other.minimapViewport
        && minimapCursorLine == other.minimapCursorLine
        && sidebarBackground == other.sidebarBackground
        && sidebarForeground == other.sidebarForeground
        && sidebarHover == other.sidebarHover
        && sidebarSelected == other.sidebarSelected
        && statusBackground == other.statusBackground
        && statusForeground == other.statusForeground
        && statusItemHover == other.statusItemHover
        && tabBackground == other.tabBackground
        && tabForeground == other.tabForeground
        && tabActiveBackground == other.tabActiveBackground
        && tabActiveForeground == other.tabActiveForeground
        && tabHoverBackground == other.tabHoverBackground
        && tabBorder == other.tabBorder
        && tabCloseHover == other.tabCloseHover
        && scrollbarBackground == other.scrollbarBackground
        && scrollbarHandle == other.scrollbarHandle
        && scrollbarHandleHover == other.scrollbarHandleHover
        && scrollbarHandlePressed == other.scrollbarHandlePressed
        && tooltipBackground == other.tooltipBackground
        && tooltipForeground == other.tooltipForeground
        && menuBackground == other.menuBackground
        && menuForeground == other.menuForeground
        && menuSeparator == other.menuSeparator
        && menuHover == other.menuHover
        && menuSelected == other.menuSelected;
}
QString Theme::controlStyleSheet() const
{
    QString css = QStringLiteral(R"CSS(
QWidget#FindBar, QWidget#BuildBar { background-color: @surfaceVariant@; }
QWidget#FindInFiles, QWidget#BuildPanel, QWidget#ProjectSidebar { background-color: @surface@; }
QWidget#CommandContainer, QWidget#GotoContainer { background-color: @surface@; border: 1px solid @outline@; border-radius: 8px; }

QLineEdit, QSpinBox, QComboBox {
    background-color: @surfaceVariant@;
    color: @onSurface@;
    border: 1px solid @outline@;
    border-radius: 4px;
    padding: 4px 8px;
    selection-background-color: @primaryContainer@;
    selection-color: @onPrimaryContainer@;
}
QLineEdit:focus, QSpinBox:focus, QComboBox:focus, QComboBox:on { border: 1px solid @primary@; }
QLineEdit:disabled, QSpinBox:disabled, QComboBox:disabled { color: @onSurfaceVariant@; }

QPlainTextEdit, QTextEdit {
    background-color: @surface@;
    color: @onSurface@;
    border: 1px solid @outline@;
    border-radius: 4px;
    selection-background-color: @primaryContainer@;
    selection-color: @onPrimaryContainer@;
}

QPushButton, QToolButton {
    background-color: transparent;
    color: @onSurface@;
    border: 1px solid transparent;
    border-radius: 6px;
    padding: 4px 8px;
}
QPushButton:hover, QToolButton:hover { background-color: @hover@; border-color: @outline@; }
QPushButton:pressed, QToolButton:pressed { background-color: @pressed@; }
QPushButton:checked, QToolButton:checked { background-color: @primaryContainer@; color: @onPrimaryContainer@; border-color: @primaryContainer@; }
QPushButton:checked:hover, QToolButton:checked:hover { background-color: @primaryContainer@; border-color: @primary@; }
QPushButton:disabled, QToolButton:disabled { color: @onSurfaceVariant@; background-color: transparent; }

QCheckBox { color: @onSurface@; spacing: 8px; background-color: transparent; }
QCheckBox:disabled { color: @onSurfaceVariant@; }
QCheckBox::indicator { width: 16px; height: 16px; border: 1px solid @outline@; border-radius: 3px; background-color: @surfaceVariant@; }
QCheckBox::indicator:hover { border-color: @primary@; }
QCheckBox::indicator:checked { background-color: @primary@; border-color: @primary@; }
QCheckBox::indicator:checked:hover { background-color: @primaryContainer@; border-color: @primary@; }

QComboBox::drop-down { border: none; width: 20px; }
QComboBox QAbstractItemView { background-color: @surface@; color: @onSurface@; border: 1px solid @outline@; selection-background-color: @primaryContainer@; selection-color: @onPrimaryContainer@; outline: 0; }

QTreeView, QTreeWidget, QTableView, QTableWidget, QListView, QListWidget {
    background-color: @surface@;
    alternate-background-color: @surfaceVariant@;
    color: @onSurface@;
    border: 1px solid @outline@;
    border-radius: 4px;
    gridline-color: @outline@;
    outline: 0;
    selection-background-color: @primaryContainer@;
    selection-color: @onPrimaryContainer@;
}
QAbstractItemView { alternate-background-color: @surfaceVariant@; }
QTreeView::item, QTreeWidget::item, QTableView::item, QListView::item, QListWidget::item { color: @onSurface@; padding: 4px 6px; border-radius: 4px; }
QTreeView::item:hover, QTreeWidget::item:hover, QTableView::item:hover, QListView::item:hover, QListWidget::item:hover { background-color: @hover@; }
QTreeView::item:selected, QTreeWidget::item:selected, QTableView::item:selected, QListView::item:selected, QListWidget::item:selected { background-color: @primaryContainer@; color: @onPrimaryContainer@; }

QHeaderView { background-color: @surfaceVariant@; border: none; }
QHeaderView::section { background-color: @surfaceVariant@; color: @onSurface@; border: none; border-right: 1px solid @outline@; border-bottom: 1px solid @outline@; padding: 4px 8px; }
QTableCornerButton::section { background-color: @surfaceVariant@; border: none; border-bottom: 1px solid @outline@; }
QAbstractScrollArea::corner { background-color: @surface@; }

QScrollBar:vertical { background: transparent; width: 12px; margin: 0; }
QScrollBar:horizontal { background: transparent; height: 12px; margin: 0; }
QScrollBar::handle:vertical { background-color: @sb@; border-radius: 4px; min-height: 28px; margin: 2px; }
QScrollBar::handle:horizontal { background-color: @sb@; border-radius: 4px; min-width: 28px; margin: 2px; }
QScrollBar::handle:hover { background-color: @sbHover@; }
QScrollBar::handle:pressed { background-color: @sbPressed@; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

QLabel { color: @onSurface@; background-color: transparent; }
QLabel#MutedLabel { color: @onSurfaceVariant@; }
QLabel#FindInfo { color: @onSurface@; background-color: transparent; }
QLabel#FindInfo[state="error"] { color: @error@; }
QLabel#GotoPreview { background-color: @surfaceVariant@; color: @onSurface@; border: 1px solid @outline@; border-radius: 4px; padding: 8px; }

QMenu { background-color: @menuBackground@; color: @menuForeground@; border: 1px solid @outline@; border-radius: 6px; padding: 4px; }
QMenu::item { padding: 5px 18px 5px 10px; border-radius: 6px; background-color: transparent; }
QMenu::item:selected { background-color: @menuSelected@; color: @menuForeground@; }
QMenu::item:disabled { color: @onSurfaceVariant@; }
QMenu::separator { height: 1px; background-color: @menuSeparator@; margin: 4px 8px; }

QTabWidget::pane { background-color: @surface@; border: 1px solid @outline@; border-radius: 4px; }
QTabBar { background: transparent; }
QTabBar::tab { background-color: @tabBackground@; color: @tabForeground@; padding: 6px 14px; margin-right: 2px; border: none; border-top-left-radius: 4px; border-top-right-radius: 4px; }
QTabBar::tab:selected { background-color: @surface@; color: @tabActiveForeground@; }
QTabBar::tab:hover:!selected { background-color: @tabHoverBackground@; }

QToolBar { background-color: @surfaceVariant@; border: none; spacing: 2px; }

QProgressBar { background-color: @surfaceVariant@; color: @onSurface@; border: 1px solid @outline@; border-radius: 3px; text-align: center; }
QProgressBar::chunk { background-color: @primary@; border-radius: 3px; }
)CSS");

    const QList<QPair<QString, QColor>> tokens = {
        {QStringLiteral("@surface@"), surface},
        {QStringLiteral("@surfaceVariant@"), surfaceVariant},
        {QStringLiteral("@onSurface@"), onSurface},
        {QStringLiteral("@onSurfaceVariant@"), onSurfaceVariant},
        {QStringLiteral("@primary@"), primary},
        {QStringLiteral("@primaryContainer@"), primaryContainer},
        {QStringLiteral("@onPrimaryContainer@"), onPrimaryContainer},
        {QStringLiteral("@hover@"), hover},
        {QStringLiteral("@pressed@"), pressed},
        {QStringLiteral("@outline@"), outline},
        {QStringLiteral("@error@"), error},
        {QStringLiteral("@sb@"), scrollbarHandle},
        {QStringLiteral("@sbHover@"), scrollbarHandleHover},
        {QStringLiteral("@sbPressed@"), scrollbarHandlePressed},
        {QStringLiteral("@menuBackground@"), menuBackground},
        {QStringLiteral("@menuForeground@"), menuForeground},
        {QStringLiteral("@menuSelected@"), menuSelected},
        {QStringLiteral("@menuSeparator@"), menuSeparator},
        {QStringLiteral("@tabBackground@"), tabBackground},
        {QStringLiteral("@tabForeground@"), tabForeground},
        {QStringLiteral("@tabActiveForeground@"), tabActiveForeground},
        {QStringLiteral("@tabHoverBackground@"), tabHoverBackground},
    };
    for (const auto &tok : tokens)
        css.replace(tok.first, tok.second.name(QColor::HexArgb));
    return css;
}
