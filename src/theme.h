#pragma once

#include <QColor>
#include <QPalette>
#include <QString>

// Single source of truth for all colors in bNote.
// Uses semantic names (not hue names) so callers never need to pick specific shades.
// Colors follow Material You / Breeze: soft greys, not pure black/white.
struct Theme {
    bool isDark = false;

    // --- Window / surface ---
    QColor background;         // main window background
    QColor surface;            // cards, dialogs, titlebar
    QColor surfaceVariant;     // tab bar, find bar, status bar, sidebar header

    // --- Window chrome (frameless window and custom titlebar) ---
    QColor titleBarForeground; // window title text
    QColor windowBorder;       // 1 px frame around the window

    // --- Text ---
    QColor onBackground;       // primary text on background
    QColor onSurface;          // primary text on surface
    QColor onSurfaceVariant;   // secondary text (muted)

    // --- Interactive ---
    QColor primary;            // accent (brand)
    QColor onPrimary;          // text on primary
    QColor primaryContainer;   // hovered/pressed backgrounds
    QColor onPrimaryContainer;

    QColor hover;              // list/item hover
    QColor pressed;            // list/item pressed
    QColor focus;              // focus ring

    // --- Borders / outlines ---
    QColor outline;            // subtle borders
    QColor outlineVariant;     // stronger borders (focus, selection)

    // --- Editor ---
    QColor editorBackground;   // editor area
    QColor editorForeground;   // editor text
    QColor selection;          // text selection
    QColor selectionInactive;  // unfocused selection
    QColor lineHighlight;      // current line highlight
    QColor matchHighlight;     // search match
    QColor currentLine;        // current line background
    QColor matchBg;            // match highlight background
    QColor error;              // error underline / lint
    QColor warning;            // build warnings

    // --- Gutter (line numbers + fold marker) ---
    QColor gutterBackground;
    QColor gutterForeground;       // line numbers
    QColor gutterForegroundActive; // current line number
    QColor gutterBorder;           // separator between gutter and editor

    // --- Syntax highlighting (semantic, map to KSyntaxHighlighting roles) ---
    QColor synKeyword;       // keywords, storage
    QColor synControlFlow;   // control flow (if, for, return)
    QColor synType;          // types, classes, interfaces
    QColor synFunction;      // functions, methods
    QColor synFunctionCall;  // function calls
    QColor synString;        // strings
    QColor synStringSpecial; // regex, interpolated
    QColor synNumber;        // numbers
    QColor synComment;       // comments
    QColor synDocComment;    // documentation comments
    QColor synPreprocessor;  // #include, #define
    QColor synOperator;      // operators
    QColor synPunctuation;   // brackets, semicolons
    QColor synConstant;      // constants, enums
    QColor synVariable;      // variables
    QColor synParameter;     // function parameters
    QColor synProperty;      // object properties
    QColor synAttribute;     // attributes, decorators
    QColor synTag;           // HTML/XML tags
    QColor synInvalid;       // invalid/illegal

    // --- Minimap ---
    QColor minimapBackground;
    QColor minimapForeground;
    QColor minimapViewport;
    QColor minimapCursorLine;

    // --- Sidebar ---
    QColor sidebarBackground;
    QColor sidebarForeground;
    QColor sidebarHover;
    QColor sidebarSelected;

    // --- Status bar ---
    QColor statusBackground;
    QColor statusForeground;
    QColor statusItemHover;

    // --- Tab bar ---
    QColor tabBackground;
    QColor tabForeground;
    QColor tabActiveBackground;
    QColor tabActiveForeground;
    QColor tabHoverBackground;
    QColor tabBorder;
    QColor tabCloseHover;

    // --- Scrollbar ---
    QColor scrollbarBackground;
    QColor scrollbarHandle;
    QColor scrollbarHandleHover;
    QColor scrollbarHandlePressed;

    // --- Tooltip ---
    QColor tooltipBackground;
    QColor tooltipForeground;

    // --- Dialog / Menu ---
    QColor menuBackground;
    QColor menuForeground;
    QColor menuSeparator;
    QColor menuHover;
    QColor menuSelected;

    // Palette for widgets that read their colours from QPalette instead of being painted by bNote.
    QPalette toPalette() const;

    // Shared style sheet for every control used inside panels (inputs, buttons,
    // check boxes, combo boxes, item views, headers, scroll bars, menus, tabs).
    // It reads only from this Theme, so no panel needs to write its own colours.
    QString controlStyleSheet() const;

    static Theme light();
    static Theme dark();

    bool operator==(const Theme &other) const;
    bool operator!=(const Theme &other) const { return !(*this == other); }
};