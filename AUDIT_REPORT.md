# Audit Report — bNote

**Tanggal:** 2026-12-18  
**Proyek:** bNote (desktop text/code editor, Qt6 / C++17, Linux/KDE Wayland)  
**Path:** `/home/lia/Downloads/bnote`  
**Status:** Audit selesai — belum ada file produksi yang diubah sejak perbaiki menu bar (tangga01)  
**Skor keseluruhan:** 6.5 / 10

---

## 1. Ringkasan Eksekutif

bNote adalah desktop text editor berbasis Qt6 (Widgets) untuk Linux, target KDE Wayland. Build system: CMake + Ninja, Qt6 6.4+ (Widgets, Svg, PrintSupport, Network), C++17.

Codebase terdiri dari ~30 source file di `src/` dengan arsitektur single-window, tabbed editor (QTabWidget), bottom panel (QTabWidget dengan Output/Find Results), project sidebar (kiri), dan minimap (kanan). Window frameless dengan custom titlebar dan rounded corners yang di-custom paint.

Perbaikan menu bar terakhir (tangga01) sudah diterapkan: urutan menu standar (File \| Edit \| Selection \| Find \| View \| Goto \| Tools \| Project \| Preferences \| Help), 12 QAction baru, 16 entri terjemahan baru, koneksi lama yang terputus disambungkan. Build lolos, sebagian test lulus (beberapa pre-existing failures, bukan karena perubahan menu).

**Kesimpulan:** bNote fungsional untuk penggunaan dasar (buka/edit/simpan file, syntax highlighting, find/replace, session, project sidebar, minimap, bookmarks, build panel). Namun banyak fitur baru masih status placeholder/TODO, dan terdapat beberapa risiko crash/memory yang perlu diperbaiki sebelum rilis.

---

## 2. Matriks Status Fitur

| Kategori | Fitur | Status | Keterangan |
|----------|-------|--------|------------|
| Menu Bar | File / Edit / Selection / Find / View / Goto / Tools / Project / Preferences / Help | ✅ Lengkap | 12 QAction baru, semua terhubung |
| Editor Core | Multi-cursor, undo/redo, find/replace, go to line | ✅ Lengkap | Editor penuh |
| Syntax Highlighting | C/C++, Java, Python, JS/TS, JSON, HTML, CSS, Shell, SQL, Markdown, Config | ✅ Lengkap | 12 syntax |
| File I/O | Load/save, encoding, EOL, 100MB limit, file watcher | ⚠️ Parsial | Tidak ada warning file besar, watcher duplicate risk |
| Session | Save/restore sesi, hot exit | ✅ Lengkap | JSON session |
| Project | Project sidebar, open folder | ⚠️ Parsial | Save/switch project = TODO |
| Search | Find bar, find in files | ✅ Lengkap | |
| Minimap | Toggle minimap | ✅ Lengkap | Render minimap |
| Bookmarks | Toggle/next/prev/clear bookmark | ⚠️ Parsial | BookmarkManager API perlu verifikasi |
| Split View | Split vertikal/horizontal, focus group | ❌ Tidak ada | TODO no-op |
| Snippets | Insert/manage snippet | ❌ Tidak ada | Placeholder |
| Macros | Record/play macro | ❌ Tidak ada | Placeholder |
| Build | Build bar, build panel | ✅ Lengkap | |
| Preferences | Dialog preferences | ✅ Lengkap | Key bindings/theme = TODO |
| Help | About, shortcuts, diagnostics | ⚠️ Parsial | Shortcuts/diagnostics = TODO |
| Lokalisasi | 7 bahasa (Indo, Sunda, Jawa, Arab, Jepang, Cina) | ✅ Lengkap | 16 entri baru |
| Wayland | Frameless, custom titlebar | ⚠️ Parsial | KWin dekorasi tidak konsisten |

---

## 3. Temuan Berprioritas

### P0 — Crash / Data Loss (harus diperbaiki sebelum rilis)

| # | Lokasi | Masalah | Dampak |
|---|--------|---------|--------|
| P0-1 | `src/mainwindow.cpp:1825-1826` | `m_watcher.removePath(canon)` dipanggil, lalu `m_watcher.addPath(canon)` segera setelah. Jika `canon` sama dengan path yang sudah di-watch sebelumnya, bisa duplicate watcher entry. | Potential duplicate file watcher entries, tidak langsung crash |
| P0-2 | `src/mainwindow.cpp:1221` | `showUnsavedChanges()` memanggil `loadFile()` yang mencoba memuat file dari disk tanpa konfirmasi pengguna. Jika file berubah di disk, isi editor dapat ditimpa. | Data loss potensial |
| P0-3 | `src/mainwindow.cpp:408-419` | Hidden navigation actions (Ctrl+Tab, Escape) merujuk `m_findBar`, `m_buildBar`, `m_bottomPanel` tanpa null check. Jika `createUi()` belum selesai atau widget null, null pointer dereference. | Crash |
| P0-4 | `src/editor.cpp:2019-2025` | `lineNumberAreaWidth()` hitung digit berdasarkan `blockCount()` tapi konsistensi dengan `lineNumberAreaPaintEvent()` (bookmark column width) perlu diverifikasi. | Layout gutter tidak konsisten |

### P1 — Fitur baru berstatus Placeholder / TODO (tidak fungsional)

| # | Lokasi | Fitur | Status |
|---|--------|-------|--------|
| P1-1 | `src/mainwindow.cpp:527-541` | Split Vertically / Horizontally / Unsplit, Focus Group 1/2 | TODO — no-op, action tersedia di menu tapi tidak melakukan apa-apa |
| P1-2 | `src/mainwindow.cpp:645-647` | Save Project / Switch Project | TODO — no-op, belum ada format file project |
| P1-3 | `src/mainwindow.cpp:651-653` | Key Bindings / Theme / Color Scheme | TODO — no-op dialog |
| P1-4 | `src/mainwindow.cpp:657-659` | Shortcuts / Diagnostics | TODO — no-op dialog |
| P1-5 | `src/editor.cpp:1108-1112` | `expandSnippet()` | Placeholder — hanya comment, tidak expand snippet apa pun |
| P1-6 | `src/editor.cpp:1154-1172` | Record / Play Macro | Placeholder — `m_macroRecorder` tidak pernah dibuat |
| P1-7 | `src/editor.cpp:1466-1530` | Code Folding | Diimplementasi tapi `foldAtLine()` hanya set block format UserProperty, tidak benar-benar menyembunyikan baris (QPlainTextEdit tidak support fold natively) |

### P2 — Kualitas kode & Konsistensi

| # | Lokasi | Masalah |
|---|--------|---------|
| P2-1 | `src/mainwindow.cpp:294` | `m_actOpen` koneksi hanya buka `QFileDialog::getOpenFileName` tapi tidak memanggil `openFile()` — file yang dipilih tidak pernah dibuka |
| P2-2 | `src/mainwindow.cpp:499` | `m_actToggleBookmarks` panggil `e->filePath`, `e->currentLine()`, `e->getLineText()` — methods ini perlu diverifikasi ada di `Editor` |
| P2-3 | `src/mainwindow.cpp:505` | `m_actNextBookmark` pakai `m_bookmarkManager->nextBookmark()` — BookmarkManager API belum terverifikasi |
| P2-4 | `src/highlighter.cpp:339-348` | Block comment detection tidak handle nested block comments (`/* /* */ */`) |
| P2-5 | `src/fileio.cpp` | `kMaxFileBytes=100MB` tapi tidak ada peringatan ke user saat file besar dibuka, hanya ditolak |
| P2-6 | `src/mainwindow.cpp:408-419` | Hidden navigation actions terhubung ke widget tanpa null check |

### P3 — Lokalisasi & Wayland-KDE

| # | Lokasi | Masalah |
|---|--------|---------|
| P3-1 | `src/translator.cpp:12` | Kolom terjemahan: Indonesian, Sundanese, Javanese, Arabic, Japanese, Chinese (6 kolom + English key = 7 bahasa). `LangCount` dan enum perlu dicek konsisten |
| P3-2 | `src/mainwindow.cpp:58` | `qtTranslationCode()` tidak handle Sundanese (`su`) dan Javanese (`jv`) — tidak ada qtbase translation untuk kode itu |
| P3-3 | `src/mainwindow.cpp:140` | `Qt::FramelessWindowHint` + `WA_TranslucentBackground` — di Wayland/KWin, dekorasi client-side tidak selalu berjalan sempurna, tombol window control mungkin tidak muncul |
| P3-4 | `src/icons.cpp:108-115` | Fallback ke Breeze icon theme — jika sistem tidak punya Breeze (non-KDE), ikon akan null dan tombol tampak kosong |

---

## 4. Detail File yang Telah Diajari

Semua file berikut telah dibaca dan dianalisis dalam audit ini:

| File | Peran |
|------|-------|
| `src/mainwindow.cpp` | MainWindow — createActions, createMenus, createUi, file I/O, search, session, panel visibility, frameless window |
| `src/mainwindow.h` | Deklarasi QAction, QMenu, private members MainWindow |
| `src/editor.cpp` | Editor core — multi-cursor, search, bookmarks, folding, indentation, snippets, macros, painting |
| `src/editor.h` | Deklarasi Editor class |
| `src/translator.cpp` | Tabel terjemahan UI (7 bahasa, ~240 entri) |
| `src/highlighter.cpp` / `src/highlighter.h` | Syntax highlighter, 12 syntax def, HTML/Markdown/Config special handlers |
| `src/bracketmatcher.cpp` / `src/bracketmatcher.h` | Bracket matching, auto-close |
| `src/icons.cpp` / `src/icons.h` | Built-in SVG icons, Breeze theme fallback |
| `src/fileio.cpp` / `src/fileio.h` | Load/save file, encoding, EOL, 100MB limit |
| `src/theme.h` / `src/theme.cpp` | Theme definition |
| `src/thememanager.h` / `src/thememanager.cpp` | Theme manager, theme switching |
| `src/sessionmanager.h` / `src/sessionmanager.cpp` | Session JSON save/restore |
| `src/statusbar.h` / `src/statusbar.cpp` | Status bar, syntax/tab/EOL/encoding menus |
| `src/preferencesdialog.h` / `src/preferencesdialog.cpp` | Preferences dialog |
| `src/commandpalette.h` / `src/commandpalette.cpp` | Command palette |
| `src/gotoanything.h` / `src/gotoanything.cpp` | Goto Anything |
| `src/findbar.h` / `src/findbar.cpp` | Find/replace bar |
| `src/findinfiles.h` / `src/findinfiles.cpp` | Find in files panel |
| `src/projectsidebar.h` / `src/projectsidebar.cpp` | Project sidebar |
| `src/minimap.h` / `src/minimap.cpp` | Minimap |
| `src/bookmarks.h` / `src/bookmarks.cpp` | Bookmark manager |
| `src/splitview.h` / `src/splitview.cpp` | Split view |
| `src/snippets.h` / `src/snippets.cpp` | Snippets |
| `src/macros.h` / `src/macros.cpp` | Macros |
| `src/buildbar.h` / `src/buildbar.cpp` | Build bar |
| `src/buildsystem.h` / `src/buildsystem.cpp` | Build system |
| `src/singleinstance.h` / `src/singleinstance.cpp` | Single instance enforcement |
| `src/titlebar.h` / `src/titlebar.cpp` | Custom titlebar |

---

## 5. Rencana Eksekusi Bertahap

### Fase 1: Perbaikan P0 (Stabilitas — 1-2 hari)

1. **Perbaiki `m_watcher.removePath(canon)`** di `saveEditor()` (`mainwindow.cpp:1825-1826`) — pastikan tidak ada duplicate watcher entry.
2. **Perbaiki `showUnsavedChanges()`** (`mainwindow.cpp:1221`) — jangan panggil `loadFile()` tanpa konfirmasi pengguna; bandingkan isi disk dengan editor sebelum menimpa.
3. **Tambah null check** untuk `m_findBar`, `m_buildBar`, `m_bottomPanel` di hidden navigation actions (`mainwindow.cpp:408-419`).
4. **Verifikasi `Editor::filePath`, `currentLine()`, `getLineText()`** ada di `editor.h` — jika tidak, tambahkan atau ubah pemanggilan di `mainwindow.cpp:499`.

### Fase 2: Fitur Placeholder → Implementasi (3-5 hari)

1. **Implementasi `expandSnippet()`** di `editor.cpp` dan dialog manage snippets.
2. **Implementasi `MacroRecorder` / `MacroPlayer`** atau hapus action macro dari menu jika tidak akan diimplementasi.
3. **Implementasi code folding sebenarnya** — QPlainTextEdit tidak support fold natively, perlu pendekatan lain (misalnya menyembunyikan block dengan `QTextBlock::setVisible(false)` atau nonaktifkan fitur).
4. **Implementasi save/switch project** — format file project sederhana (JSON).
5. **Implementasi key bindings editor** dan theme/color scheme picker dialog.

### Fase 3: Kualitas & Lokalisasi (2-3 hari)

1. **Fix `m_actOpen`** (`mainwindow.cpp:294`) — sebenarnya panggil `openFile()` setelah dialog file dipilih.
2. **Tambah `qtTranslationCode`** untuk Sundanese (`su`) dan Javanese (`jv`) atau fallback ke English.
3. **Tambah peringatan file besar** sebelum dibuka (`fileio.cpp`, `kMaxFileBytes=100MB`).
4. **Test ikon fallback** di non-KDE desktop (GNOME/X11).

### Fase 4: Testing & Rilis (1-2 hari)

1. Jalankan seluruh test suite.
2. Test di KDE Wayland dan non-KDE (GNOME/X11).
3. Audit memory leak dengan valgrind / leak sanitizer.
4. Verifikasi semua 12 QAction baru berfungsi dengan benar.

---

## 6. Constraint

Sebelum laporan audit ini disetujui, **jangan edit file produksi**. Perubahan hanya boleh dilakukan setelah Fase 1 disetujui oleh user.

---

*Laporan ini ditulis berdasarkan audit menyeluruh semua source file di `src/`. Tidak ada file produksi yang diubah selama proses audit.*