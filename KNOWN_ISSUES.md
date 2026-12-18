# Known Issues — bNote 1.0.0

## Editor logic bugs (pre-existing, not regressions from Fase 1–3)

These 4 bugs exist in `src/editor.cpp` and were present before Fase 1–3. They are intentionally out of scope for this release cycle.

| # | Test | Symptom | Location |
|---|------|---------|----------|
| 1 | `lineOperations()` | `moveLines()` produces `"\na\nb\nb\nc"` instead of `"b\na\nb\nc"` | `tests/test_bnote.cpp:186` |
| 2 | `caseTransform()` | `toLowerCase()` yields `"HELLO world"` instead of `"hello world"` | `tests/test_bnote.cpp:225` |
| 3 | `autoIndentOnEnter()` | `handleEnter()` inserts `"\n"` instead of `"\n    "` after `if (x) {` | `tests/test_bnote.cpp:267` |
| 4 | `braceExpansionOnEnter()` | `handleEnter()` yields `"{\n}"` instead of `"{\n  \n}"` | `tests/test_bnote.cpp:280` |

## Offscreen platform test failures (pre-existing, CI-only)

These 3 tests fail only under `QT_QPA_PLATFORM=offscreen` (headless CI). They pass on desktop platforms.

| # | Test | Symptom | Cause |
|---|------|---------|-------|
| 5 | `windowOpenEditSave()` | `tabCount()` returns 16 instead of 1 | Empty `QFileDialog` under offscreen |
| 6 | `windowOpensNonexistentPathAsNewFile()` | `QFile::exists(path)` returns FALSE | Empty `QFileDialog` under offscreen |
| 7 | `secondInstanceOpensFilesAsTabsInFirstWindow()` | `tabCount()` returns 19 instead of 2 | Empty `QFileDialog` under offscreen |

## Fase 1–3 feature notes (not bugs)

- **Theme / Color Scheme dialog** (`showThemeColorSchemeDialog`): exposes System, Dark, and Light options, matching `ThemeManager::Mode::System/Dark/Light`. Default is `Mode::System` which follows the system color scheme via `systemPrefersDark()`.
- **Key Bindings dialog**: shortcuts are persisted via `QSettings` (`loadShortcuts()` after `createActions()`, `saveShortcuts()` in `saveSettings()`). Conflict validation is present but not blocking — duplicate shortcuts are warned, not prevented.
- **Save / Switch Project**: uses JSON `.bnoteproj` files. Project switching reloads the window state from the project file.
- **Stub actions hidden**: Split Vertically/Horizontally/Unsplit, Focus Group 1/2, Record Macro, Play Macro, Code Folding are set invisible to avoid confusing stub behavior.

## Test suite status

- **24 passed, 7 failed** — all 7 failures are pre-existing (items 1–7 above). No regressions introduced by Fase 1–3.
- Build: clean (only pre-existing unused-parameter warnings in lambdas).
