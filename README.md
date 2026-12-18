# bNote

Editor teks sederhana untuk B-OS. Qt6 murni (tanpa KDE Frameworks), tanpa titlebar sistem.

![bNote Screenshot](screenshots/bnote.png)

## Build

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev libqt6svg6-dev
cmake -S . -B build -G Ninja && cmake --build build
sudo cmake --install build        # bnote, .desktop, ikon
```

Dependensi runtime: libqt6widgets6, libqt6svg6, libqt6printsupport6, libqt6network6.

## Fitur

- Titlebar kustom: menu, baru, buka, simpan, undo, redo, cari, dan kontrol jendela
- Instance tunggal: membuka file dari file manager menambahkan tab ke window yang sudah terbuka, bukan window baru
- Tab, cari/ganti (regex, whole word, match case), ke baris, nomor baris, word wrap, zoom
- Highlight sintaks (C/C++, Java/Kotlin/C#, Python, JS/TS, JSON, HTML/XML, CSS, Shell, SQL, Markdown, INI/YAML)
- Encoding UTF-8/UTF-8 BOM/UTF-16/ISO-8859-1 dan akhir baris LF/CRLF/CR dipertahankan
- Deteksi file yang diubah program lain, drag and drop, cetak
- Tema Otomatis/Terang/Gelap; bahasa: Indonesia, English, Sunda, Jawa, Arab, Jepang, Mandarin

## Tes

```bash
cmake -S . -B build -G Ninja -DBNOTE_BUILD_TESTS=ON && cmake --build build
QT_QPA_PLATFORM=offscreen build/bnote_tests
```

Terjemahan Sunda dan Jawa adalah upaya terbaik; sebaiknya dicek penutur asli (src/translator.cpp).

## Lisensi

GPL-3.0-or-later
