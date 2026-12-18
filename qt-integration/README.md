# Menyeragamkan tombol jendela aplikasi Qt dengan tema BOS

Aplikasi seperti bMusic, BeeTerm, BeeRAR memakai titlebar buatan sendiri (tanpa titlebar bawaan),
sehingga tombolnya tidak ikut tema sistem. Pustaka kecil ini membuat tombol aplikasi **digambar dari
file SVG dekorasi yang sama dengan KWin**, jadi bentuk, ukuran (22 px), jarak (6 px), urutan tombol,
dan keadaan hover/ditekan/tidak aktif selalu identik dengan jendela lain. Saat dekorasi diganti
(BOS <-> BOSWin) di System Settings, tombol di aplikasi ikut berubah langsung tanpa restart.

Tidak perlu titlebar bawaan: aplikasi tetap `Qt::FramelessWindowHint`.

## Cara pakai (Qt 6, modul Widgets + Svg)
1. Salin folder `qt-integration` ke proyek, lalu di `CMakeLists.txt` aplikasi:
```cmake
add_subdirectory(qt-integration)          # atau: add_subdirectory(third_party/qt-integration)
target_link_libraries(bmusic PRIVATE bos-window-controls)
```
(Matikan contoh dengan `-DBOS_BUILD_EXAMPLE=OFF`.)

2. Ganti tombol buatan sendiri di titlebar dengan satu widget:
```cpp
#include "bos_window_controls.h"

titleLayout->addWidget(new bos::WindowControls(titleBar));   // minimize, maximize, close
new bos::TitleBarDragFilter(titleBar);                        // seret = pindah, klik dua kali = maximize
```
`WindowControls` mengurus sendiri: minimize/maximize/restore/close, ikon restore saat jendela
maximize, tampilan tidak aktif saat jendela kehilangan fokus, dan urutan tombol dari
`ButtonsOnRight` di `kwinrc` (default `IAX`).

## Dari mana tampilan diambil
1. `~/.config/kwinrc` -> tema dekorasi aktif dan urutan tombol.
2. `~/.local/share/aurorae/themes/<tema>/` -> `close.svg`, `minimize.svg`, `maximize.svg`, `restore.svg`,
   dan `<tema>rc` (ukuran tombol dan jarak).
3. Bila tema belum terpasang atau bukan tema Aurorae, dipakai salinan BOSWin yang tertanam di
   aplikasi (`resources/BOSWin`), sehingga aplikasi tetap tampil benar di komputer tanpa tema.

Folder `resources/BOSWin` adalah salinan dari `aurorae/BOSWin`. Bila SVG tema diubah, salin ulang
agar cadangan tertanam tetap sama.

## Diuji
Dikompilasi dengan Qt 6.4 dan dirender pada platform `offscreen`: mode cadangan tertanam, serta
mode membaca tema terpasang dengan urutan tombol dari `kwinrc`. Perpindahan jendela
(`startSystemMove`) dan reaksi pada perubahan tema saat aplikasi berjalan belum diuji di sesi KDE
nyata.
