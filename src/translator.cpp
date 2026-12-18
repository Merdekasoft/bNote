#include "translator.h"

#include <QHash>
#include <QLocale>

namespace {

Tr::Lang g_lang = Tr::Lang::English;

// Column order: Indonesian, Sundanese, Javanese, Arabic, Japanese, Chinese (Simplified).
// English is the key itself.
struct Entry {
    const char *key;
    const char *tr[6];
};

const Entry kTable[] = {
    {"Undo", {"Urungkan", "Batalkeun", "Batalno", "تراجع", "元に戻す", "撤销"}},
    {"Redo", {"Ulangi", "Ulang deui", "Baleni", "إعادة", "やり直し", "重做"}},
    {"Cut", {"Potong", "Gunting", "Potong", "قص", "切り取り", "剪切"}},
    {"Copy", {"Salin", "Salin", "Salin", "نسخ", "コピー", "复制"}},
    {"Paste", {"Tempel", "Témpél", "Tempel", "لصق", "貼り付け", "粘贴"}},
    {"Delete", {"Hapus", "Hapus", "Busak", "حذف", "削除", "删除"}},
    {"Select All", {"Pilih Semua", "Pilih Sadayana", "Pilih Kabeh", "تحديد الكل", "すべて選択", "全选"}},
    {"The file is too large to open (limit %1 MB).",
     {"File terlalu besar untuk dibuka (batas %1 MB).", "Berkasna badag teuing pikeun dibuka (watesna %1 MB).",
      "Berkase kegedhen kanggo dibukak (watesé %1 MB).", "الملف كبير جدًا للفتح (الحد %1 ميغابايت).",
      "ファイルが大きすぎて開けません（上限 %1 MB）。", "文件太大，无法打开（上限 %1 MB）。"}},
    {"This looks like a binary file and cannot be opened as text.",
     {"Ini tampaknya file biner dan tidak bisa dibuka sebagai teks.",
      "Ieu sigana berkas binér sarta teu bisa dibuka salaku téks.",
      "Iki katone berkas binèr lan ora bisa dibukak minangka teks.",
      "يبدو أن هذا ملف ثنائي ولا يمكن فتحه كنص.", "バイナリファイルのようです。テキストとして開けません。",
      "这似乎是二进制文件，无法作为文本打开。"}},
    {"Invalid pattern", {"Pola tidak valid", "Pola teu valid", "Pola ora valid", "نمط غير صالح", "無効なパターン", "无效的模式"}},
    {"No results", {"Tidak ada hasil", "Teu aya hasil", "Ora ana asil", "لا نتائج", "結果なし", "无结果"}},
    {"%1 of %2", {"%1 dari %2", "%1 ti %2", "%1 saka %2", "%1 من %2", "%1 / %2", "%1 / %2"}},
    {"%1 replaced", {"%1 diganti", "%1 diganti", "%1 diganti", "تم استبدال %1", "%1 件置換", "已替换 %1 处"}},
    {"Find", {"Cari", "Téangan", "Golek", "بحث", "検索", "查找"}},
    {"Replace with", {"Ganti dengan", "Gantina ku", "Ganti karo", "استبدال بـ", "置換後の文字列", "替换为"}},
    {"Replace", {"Ganti", "Gantian", "Ganti", "استبدال", "置換", "替换"}},
    {"Replace All", {"Ganti Semua", "Gantian Sadayana", "Ganti Kabeh", "استبدال الكل", "すべて置換", "全部替换"}},
    {"Match case", {"Cocokkan huruf besar/kecil", "Cocogkeun hurup gedé/leutik", "Cocogna huruf gedhé/cilik",
                    "مطابقة حالة الأحرف", "大文字と小文字を区別", "区分大小写"}},
    {"Whole word", {"Kata utuh", "Kecap lengkep", "Tembung wutuh", "كلمة كاملة", "単語単位", "全字匹配"}},
    {"Regular expression", {"Ekspresi reguler", "Éksprési réguler", "Ekspresi reguler", "تعبير نمطي", "正規表現", "正则表达式"}},
    {"Find Previous", {"Cari Sebelumnya", "Téangan Samemehna", "Golek Sadurunge", "البحث السابق", "前を検索", "查找上一个"}},
    {"Find Next", {"Cari Berikutnya", "Téangan Salajengna", "Golek Sabanjure", "البحث التالي", "次を検索", "查找下一个"}},
    {"Close", {"Tutup", "Tutup", "Tutup", "إغلاق", "閉じる", "关闭"}},
    {"Plain Text", {"Teks Biasa", "Téks Biasa", "Teks Biasa", "نص عادي", "プレーンテキスト", "纯文本"}},
    {"Config / INI / YAML", {"Konfigurasi / INI / YAML", "Konfigurasi / INI / YAML", "Konfigurasi / INI / YAML",
                             "الإعدادات / INI / YAML", "設定 / INI / YAML", "配置 / INI / YAML"}},
    {"Menu", {"Menu", "Menu", "Menu", "القائمة", "メニュー", "菜单"}},
    {"New", {"Baru", "Anyar", "Anyar", "جديد", "新規", "新建"}},
    {"Open…", {"Buka…", "Buka…", "Bukak…", "فتح…", "開く…", "打开…"}},
    {"Save", {"Simpan", "Simpen", "Simpen", "حفظ", "保存", "保存"}},
    {"Save As…", {"Simpan Sebagai…", "Simpen Salaku…", "Simpen Minangka…", "حفظ باسم…", "名前を付けて保存…", "另存为…"}},
    {"Save All", {"Simpan Semua", "Simpen Sadayana", "Simpen Kabeh", "حفظ الكل", "すべて保存", "全部保存"}},
    {"Print…", {"Cetak…", "Citak…", "Cithak…", "طباعة…", "印刷…", "打印…"}},
    {"Close Tab", {"Tutup Tab", "Tutup Tab", "Tutup Tab", "إغلاق التبويب", "タブを閉じる", "关闭标签页"}},
    {"Quit", {"Keluar", "Kaluar", "Metu", "خروج", "終了", "退出"}},
    {"Delete Line", {"Hapus Baris", "Hapus Baris", "Busak Baris", "حذف السطر", "行を削除", "删除行"}},
    {"Duplicate Line", {"Gandakan Baris", "Gandakeun Baris", "Gandakna Baris", "تكرار السطر", "行を複製", "复制行"}},
    {"Move Line Up", {"Pindahkan Baris ke Atas", "Pindahkeun Baris ka Luhur", "Pindhahna Baris Munggah",
                      "نقل السطر لأعلى", "行を上へ移動", "上移一行"}},
    {"Move Line Down", {"Pindahkan Baris ke Bawah", "Pindahkeun Baris ka Handap", "Pindhahna Baris Mudhun",
                        "نقل السطر لأسفل", "行を下へ移動", "下移一行"}},
    {"Uppercase", {"Huruf Besar", "Hurup Gedé", "Huruf Gedhé", "أحرف كبيرة", "大文字に変換", "转为大写"}},
    {"Lowercase", {"Huruf Kecil", "Hurup Leutik", "Huruf Cilik", "أحرف صغيرة", "小文字に変換", "转为小写"}},
    {"Sort Lines", {"Urutkan Baris", "Urutkeun Baris", "Urutna Baris", "فرز الأسطر", "行を並べ替え", "排序行"}},
    {"Find…", {"Cari…", "Téangan…", "Golek…", "بحث…", "検索…", "查找…"}},
    {"Replace…", {"Ganti…", "Gantian…", "Ganti…", "استبدال…", "置換…", "替换…"}},
    {"Go to Line…", {"Ke Baris…", "Angkat ka Baris…", "Menyang Baris…", "انتقال إلى سطر…", "行へ移動…", "转到行…"}},
    {"Word Wrap", {"Bungkus Kata", "Bungkus Kecap", "Bungkus Tembung", "التفاف الكلمات", "右端で折り返す", "自动换行"}},
    {"Line Numbers", {"Nomor Baris", "Nomer Baris", "Nomer Baris", "أرقام الأسطر", "行番号", "行号"}},
    {"Highlight Current Line", {"Sorot Baris Saat Ini", "Sorot Baris Ayeuna", "Sorot Baris Saiki",
                                "تمييز السطر الحالي", "現在の行を強調", "高亮当前行"}},
    {"Zoom In", {"Perbesar", "Gedéan", "Gedhekna", "تكبير", "拡大", "放大"}},
    {"Zoom Out", {"Perkecil", "Leutikan", "Cilikna", "تصغير", "縮小", "缩小"}},
    {"Reset Zoom", {"Atur Ulang Zoom", "Setél Ulang Zoom", "Setel Ulang Zoom", "إعادة ضبط التكبير", "ズームをリセット", "重置缩放"}},
    {"Editor Font…", {"Font Editor…", "Font Éditor…", "Font Editor…", "خط المحرر…", "エディターのフォント…", "编辑器字体…"}},
    {"Insert Spaces Instead of Tabs", {"Gunakan Spasi, Bukan Tab", "Paké Spasi, Lain Tab", "Nganggo Spasi, Dudu Tab",
                                       "استخدام مسافات بدل علامات التبويب", "タブの代わりにスペースを挿入",
                                       "使用空格代替制表符"}},
    {"Auto Indent", {"Indentasi Otomatis", "Indéntasi Otomatis", "Indentasi Otomatis", "مسافة بادئة تلقائية", "自動インデント", "自动缩进"}},
    {"About bNote", {"Tentang bNote", "Ngeunaan bNote", "Bab bNote", "حول bNote", "bNote について", "关于 bNote"}},
    {"Clear Recent Files", {"Hapus Riwayat File", "Hapus Riwayat Berkas", "Busak Riwayat Berkas",
                            "مسح الملفات الأخيرة", "最近のファイルを消去", "清除最近文件"}},
    {"Open Files", {"Buka File", "Buka Berkas", "Bukak Berkas", "فتح ملفات", "ファイルを開く", "打开文件"}},
    {"All Files", {"Semua File", "Sadaya Berkas", "Kabeh Berkas", "كل الملفات", "すべてのファイル", "所有文件"}},
    {"Open Recent", {"Buka Terbaru", "Buka Anyar-anyar", "Bukak Anyar", "فتح الأخيرة", "最近使ったファイル", "最近打开"}},
    {"File", {"File", "Fichier", "Berkas", "ملف", "ファイル", "文件"}},
    {"Help", {"Help", "Aide", "Bantuan", "مساعدة", "ヘルプ", "帮助"}},
    {"Edit", {"Edit", "Édit", "Sunting", "تحرير", "編集", "编辑"}},
    {"Search", {"Pencarian", "Panéangan", "Panelusuran", "بحث", "検索", "搜索"}},
    {"View", {"Tampilan", "Témbongan", "Tampilan", "عرض", "表示", "视图"}},
    {"Preferences", {"Preferensi", "Préferénsi", "Preferensi", "التفضيلات", "設定", "首选项"}},
    {"Language", {"Bahasa", "Basa", "Basa", "اللغة", "言語", "语言"}},
    {"Tab Width", {"Lebar Tab", "Lébar Tab", "Jembar Tab", "عرض علامة التبويب", "タブ幅", "制表符宽度"}},
    {"Minimize", {"Minimalkan", "Minimalkeun", "Minimalna", "تصغير النافذة", "最小化", "最小化"}},
    {"Maximize", {"Maksimalkan", "Maksimalkeun", "Maksimalna", "تكبير النافذة", "最大化", "最大化"}},
    {"Restore", {"Pulihkan", "Pulihkeun", "Pulihna", "استعادة", "元のサイズに戻す", "还原"}},
    {"Syntax Highlighting", {"Penyorotan Sintaks", "Sorotan Sintaks", "Penyorotan Sintaks", "تمييز الصياغة",
                             "シンタックスハイライト", "语法高亮"}},
    {"Indentation", {"Indentasi", "Indéntasi", "Indentasi", "المسافة البادئة", "インデント", "缩进"}},
    {"Line Endings", {"Akhir Baris", "Tungtung Baris", "Pungkasan Baris", "نهايات الأسطر", "改行コード", "行尾"}},
    {"Encoding", {"Encoding", "Encoding", "Encoding", "الترميز", "エンコーディング", "编码"}},
    {"Editor Font", {"Font Editor", "Font Éditor", "Font Editor", "خط المحرر", "エディターのフォント", "编辑器字体"}},
    {"Could not open “%1”", {"Tidak dapat membuka “%1”", "Teu bisa muka “%1”", "Ora bisa mbukak “%1”",
                             "تعذّر فتح «%1»", "「%1」を開けませんでした", "无法打开“%1”"}},
    {"Save changes to “%1” before closing?",
     {"Simpan perubahan pada “%1” sebelum menutup?", "Simpen parobahan dina “%1” méméh nutup?",
      "Simpen owah-owahan ing “%1” sadurunge nutup?", "هل تريد حفظ التغييرات في «%1» قبل الإغلاق؟",
      "閉じる前に「%1」への変更を保存しますか？", "关闭前是否保存对“%1”的更改？"}},
    {"Your changes will be lost if you don't save them.",
     {"Perubahan Anda akan hilang jika tidak disimpan.", "Parobahan anjeun bakal leungit lamun teu disimpen.",
      "Owah-owahanmu bakal ilang yen ora disimpen.", "ستفقد تغييراتك إذا لم تحفظها.",
      "保存しないと変更内容は失われます。", "如果不保存，您的更改将会丢失。"}},
    {"Don't Save", {"Jangan Simpan", "Ulah Disimpen", "Aja Disimpen", "عدم الحفظ", "保存しない", "不保存"}},
    {"Cancel", {"Batal", "Batal", "Batal", "إلغاء", "キャンセル", "取消"}},
    {"Save As", {"Simpan Sebagai", "Simpen Salaku", "Simpen Minangka", "حفظ باسم", "名前を付けて保存", "另存为"}},
    {"Could not save “%1”", {"Tidak dapat menyimpan “%1”", "Teu bisa nyimpen “%1”", "Ora bisa nyimpen “%1”",
                             "تعذّر حفظ «%1»", "「%1」を保存できませんでした", "无法保存“%1”"}},
    {"Some characters cannot be stored in the selected encoding.",
     {"Beberapa karakter tidak dapat disimpan dengan encoding yang dipilih.",
      "Sababaraha karakter teu bisa disimpen ku encoding anu dipilih.",
      "Sawetara karakter ora bisa disimpen nganggo encoding sing dipilih.",
      "لا يمكن تخزين بعض الأحرف بالترميز المحدد.", "選択したエンコーディングでは保存できない文字があります。",
      "所选编码无法保存部分字符。"}},
    {"The file was saved as UTF-8 instead.",
     {"File disimpan sebagai UTF-8.", "Berkas disimpen salaku UTF-8.", "Berkas disimpen minangka UTF-8.",
      "تم حفظ الملف بترميز UTF-8 بدلًا من ذلك.", "代わりに UTF-8 で保存しました。", "已改用 UTF-8 保存文件。"}},
    {"Close Other Tabs", {"Tutup Tab Lainnya", "Tutup Tab Séjénna", "Tutup Tab Liyane", "إغلاق التبويبات الأخرى",
                          "他のタブを閉じる", "关闭其他标签页"}},
    {"Copy File Path", {"Salin Lokasi File", "Salin Lokasi Berkas", "Salin Lokasi Berkas", "نسخ مسار الملف",
                        "ファイルパスをコピー", "复制文件路径"}},
    {"Untitled %1", {"Tanpa Judul %1", "Teu Aya Judul %1", "Tanpa Judul %1", "بدون عنوان %1", "無題 %1", "未命名 %1"}},
    {"Spaces: %1", {"Spasi: %1", "Spasi: %1", "Spasi: %1", "مسافات: %1", "スペース: %1", "空格: %1"}},
    {"Tab Size: %1", {"Ukuran Tab: %1", "Ukuran Tab: %1", "Ukuran Tab: %1", "حجم التبويب: %1", "タブ幅: %1", "制表符: %1"}},
    {"“%1” was changed by another program.",
     {"“%1” diubah oleh program lain.", "“%1” dirobah ku program séjén.", "“%1” diowahi program liya.",
      "تم تغيير «%1» بواسطة برنامج آخر.", "「%1」は他のプログラムによって変更されました。", "“%1”已被其他程序修改。"}},
    {"Reloading will discard your unsaved changes.",
     {"Memuat ulang akan membuang perubahan yang belum disimpan.",
      "Muka deui bakal ngabuang parobahan nu can disimpen.",
      "Mbukak maneh bakal mbuwang owah-owahan sing durung disimpen.",
      "ستؤدي إعادة التحميل إلى تجاهل التغييرات غير المحفوظة.", "再読み込みすると未保存の変更は破棄されます。",
      "重新加载将丢弃未保存的更改。"}},
    {"Do you want to reload it?", {"Muat ulang file ini?", "Muka deui berkasna?", "Dibukak maneh?",
                                   "هل تريد إعادة تحميله؟", "再読み込みしますか？", "是否重新加载？"}},
    {"Reload", {"Muat Ulang", "Muka Deui", "Bukak Maneh", "إعادة التحميل", "再読み込み", "重新加载"}},
    {"Keep Current", {"Pertahankan", "Pertahankeun", "Pertahanake", "الإبقاء على الحالي", "現在のまま", "保留当前内容"}},
    {"Go to Line", {"Ke Baris", "Angkat ka Baris", "Menyang Baris", "انتقال إلى سطر", "行へ移動", "转到行"}},
    {"Line number:", {"Nomor baris:", "Nomer baris:", "Nomer baris:", "رقم السطر:", "行番号:", "行号："}},
    {"Print", {"Cetak", "Citak", "Cithak", "طباعة", "印刷", "打印"}},
    {"A simple, fast text editor for B-OS.",
     {"Editor teks sederhana dan cepat untuk B-OS.", "Éditor téks basajan jeung gancang pikeun B-OS.",
      "Editor teks prasaja lan cepet kanggo B-OS.", "محرر نصوص بسيط وسريع لنظام B-OS.",
      "B-OS 向けのシンプルで高速なテキストエディター。", "适用于 B-OS 的简洁快速的文本编辑器。"}},
    {"Ln %1, Col %2", {"Baris %1, Kol %2", "Baris %1, Kol %2", "Baris %1, Kol %2", "سطر %1، عمود %2",
                       "行 %1、列 %2", "行 %1，列 %2"}},
    {"%1 selected", {"%1 dipilih", "%1 dipilih", "%1 kapilih", "%1 محدد", "%1 文字選択", "已选 %1 个字符"}},
    {"OK", {"OK", "OK", "OK", "موافق", "OK", "确定"}},

    // New feature translations
    {"Command Palette…", {"Palet Perintah…", "Palét Perintah…", "Palèt Perintah…", "لوحة الأوامر…",
                          "コマンドパレット…", "命令面板…"}},
    {"Goto Anything…", {"Lompat ke Sembarang…", "Lompat ka Sajaba…", "Lompat menyang Sembarang…", "الانتقال إلى أي شيء…",
                        "何でも開く…", "跳转到任意位置…"}},
    {"Toggle Project Sidebar", {"Tampilkan/ Sembunyikan Sidebar Proyek", "Tampilkeun/ Sembunyikeun Sidebar Proyék",
                                "Tampilna/ Sembunyakna Sidebar Proyek", "تبديل الشريط الجانبي للمشروع",
                                "プロジェクトサイドバーの切り替え", "切换项目侧边栏"}},
    {"Find in Files…", {"Cari di File…", "Téangan di Berkas…", "Golek ing Berkas…", "البحث في الملفات…",
                        "ファイル内検索…", "在文件中查找…"}},
    {"Toggle Minimap", {"Tampilkan/ Sembunyikan Minimap", "Tampilkeun/ Sembunyikeun Minimap",
                        "Tampilna/ Sembunyakna Minimap", "تبديل الخريطة المصغرة",
                        "ミニマップの切り替え", "切换缩略图"}},
    {"Toggle Bookmarks", {"Tampilkan/ Sembunyikan Bookmark", "Tampilkeun/ Sembunyikeun Bookmark",
                          "Tampilna/ Sembunyakna Bookmark", "تبديل الإشارات المرجعية",
                          "ブックマークの切り替え", "切换书签"}},
    {"Next Bookmark", {"Bookmark Berikutnya", "Bookmark Salajengna", "Bookmark Sabanjure", "الإشارة المرجعية التالية",
                       "次のブックマーク", "下一个书签"}},
    {"Previous Bookmark", {"Bookmark Sebelumnya", "Bookmark Samemehna", "Bookmark Sadurunge", "الإشارة المرجعية السابقة",
                           "前のブックマーク", "上一个书签"}},
    {"Clear Bookmarks", {"Hapus Semua Bookmark", "Hapus Sadaya Bookmark", "Busak Kabeh Bookmark", "مسح جميع الإشارات المرجعية",
                         "すべてのブックマークを消去", "清除所有书签"}},
    {"Split Vertically", {"Bagi Vertikal", "Bagi Vertikal", "Bagi Vertikal", "تقسيم عمودي",
                          "垂直分割", "垂直分割"}},
    {"Split Horizontally", {"Bagi Horizontal", "Bagi Horizontal", "Bagi Horizontal", "تقسيم أفقي",
                            "水平分割", "水平分割"}},
    {"Unsplit", {"Gabungkan", "Gabungkeun", "Gabungna", "إلغاء التقسيم", "分割解除", "取消分割"}},
    {"Focus Group 1", {"Fokus ke Grup 1", "Fokus ka Grup 1", "Fokus menyang Grup 1", "التركيز على المجموعة 1",
                       "グループ 1 にフォーカス", "聚焦到组 1"}},
    {"Focus Group 2", {"Fokus ke Grup 2", "Fokus ka Grup 2", "Fokus menyang Grup 2", "التركيز على المجموعة 2",
                       "グループ 2 にフォーカス", "聚焦到组 2"}},
    {"Insert Snippet…", {"Sisipkan Snippet…", "Sisipkeun Snippet…", "Sisipna Snippet…", "إدراج مقتطف…",
                         "スニペットを挿入…", "插入代码片段…"}},
    {"Manage Snippets…", {"Kelola Snippet…", "Kelola Snippet…", "Kelola Snippet…", "إدارة المقتطفات…",
                          "スニペットの管理…", "管理代码片段…"}},
    {"Record Macro", {"Rekam Macro", "Rékam Macro", "Rekam Macro", "تسجيل الماكرو",
                      "マクロの記録", "录制宏"}},
    {"Play Macro", {"Putar Macro", "Putar Macro", "Putar Macro", "تشغيل الماكرو",
                    "マクロの再生", "播放宏"}},
    {"Build", {"Bangun", "Bangun", "Bangun", "بناء", "ビルド", "构建"}},
    {"Preferences…", {"Preferensi…", "Préferénsi…", "Preferensi…", "التفضيلات…",
                      "設定…", "首选项…"}},
    {"Auto Close Brackets", {"Tutup Kurung Otomatis", "Tutup Kurung Otomatis", "Tutup Kurung Otomatis",
                             "إغلاق الأقواس تلقائيًا", "括弧を自動で閉じる", "自动闭合括号"}},
    {"Show Whitespace", {"Tampilkan Spasi Putih", "Tampilkeun Spasi Putih", "Tampilna Spasi Putih",
                         "إظهار المسافات", "空白文字を表示", "显示空白字符"}},
    {"Show Rulers", {"Tampilkan Penggaris", "Tampilkeun Penggaris", "Tampilna Penggaris", "إظهار المساطر",
                     "ルーラーを表示", "显示标尺"}},
    {"Code Folding", {"Lipatan Kode", "Lipatan Kode", "Lipatan Kode", "طي الكود",
                      "コードの折りたたみ", "代码折叠"}},
    {"Match Brackets", {"Cocokkan Kurung", "Cocogkeun Kurung", "Cocogna Kurung", "مطابقة الأقواس",
                        "括弧の対応", "括号匹配"}},
    {"Multi-Cursor", {"Multi-Kursor", "Multi-Kursor", "Multi-Kursor", "مؤشرات متعددة",
                      "マルチカーソル", "多光标"}},
    {"Selection", {"Seleksi", "Seleksi", "Seleksi", "تحديد", "選択", "选择"}},
    {"Find", {"Cari", "Téangan", "Golek", "بحث", "検索", "查找"}},
    {"Goto", {"Lompat", "Lompat ka", "Menyang", "انتقال", "移動", "转到"}},
    {"Tools", {"Alat", "Alat", "Alat", "أدوات", "ツール", "工具"}},
    {"Project", {"Proyek", "Proyék", "Proyek", "مشروع", "プロジェクト", "项目"}},
    {"Add Cursor Above", {"Tambahkan Kursor di Atas", "Tambaheun Kursor ka Luhur", "Tambahe Kursor Munggah",
                          "إضافة مؤشر أعلاه", "上にカーソルを追加", "上方添加光标"}},
    {"Add Cursor Below", {"Tambahkan Kursor di Bawah", "Tambaheun Kursor ka Handap", "Tambahe Kursor Mudhun",
                          "إضافة مؤشر أدناه", "下にカーソルを追加", "下方添加光标"}},
    {"Split into Lines", {"Pecah menjadi Baris", "Bageus jadi Baris", "Bage jadi Baris", "تقسيم إلى أسطر",
                          "行に分割", "拆分为行"}},
    {"Expand Selection", {"Perluas Seleksi", "Leueuleukeun Seleksi", "Luwihake Seleksi", "توسيع التحديد",
                          "選択を展開", "扩展选择"}},
    {"Open Folder", {"Buka Folder", "Buka Foldeur", "Bukak Folder", "فتح مجلد", "フォルダを開く", "打开文件夹"}},
    {"Save Project", {"Simpan Proyek", "Simpen Proyék", "Simpen Proyek", "حفظ المشروع", "プロジェクトを保存", "保存项目"}},
    {"Switch Project", {"Ganti Proyek", "Ganti Proyék", "Ganti Proyek", "التبديل إلى المشروع", "プロジェクトを切り替え", "切换项目"}},
    {"Key Bindings", {"Tombol Pintas", "Tombol Pintas", "Tombol Pintas", "اختصارات المفاتيح", "キー割り当て", "快捷键"}},
    {"Theme / Color Scheme", {"Tema / Skema Warna", "Téma / Skéma Warna", "Téma / Skéma Warna",
                              "السمة / مخطط الألوان", "テーマ / 配色スキーム", "主题 / 配色方案"}},
    {"Shortcuts", {"Pintasan", "Pintasan", "Pintasan", "اختصارات", "ショートカット", "快捷方式"}},
    {"Diagnostics", {"Diagnostik", "Diagnostik", "Diagnostik", "تشخيص", "診断", "诊断"}},
};

const QHash<QByteArray, const Entry *> &index()
{
    static const QHash<QByteArray, const Entry *> h = [] {
        QHash<QByteArray, const Entry *> m;
        for (const Entry &e : kTable)
            m.insert(QByteArray(e.key), &e);
        return m;
    }();
    return h;
}

} // namespace

namespace Tr {

void setLanguage(Lang lang)
{
    g_lang = lang;
}

Lang language()
{
    return g_lang;
}

QString t(const char *key)
{
    if (g_lang == Lang::English)
        return QString::fromUtf8(key);
    const Entry *e = index().value(QByteArray(key), nullptr);
    if (!e)
        return QString::fromUtf8(key);
    const char *s = e->tr[int(g_lang) - 1];
    return (s && *s) ? QString::fromUtf8(s) : QString::fromUtf8(key);
}

QString nativeName(Lang lang)
{
    switch (lang) {
    case Lang::English: return QStringLiteral("English");
    case Lang::Indonesian: return QStringLiteral("Bahasa Indonesia");
    case Lang::Sundanese: return QStringLiteral("Basa Sunda");
    case Lang::Javanese: return QStringLiteral("Basa Jawa");
    case Lang::Arabic: return QStringLiteral("العربية");
    case Lang::Japanese: return QStringLiteral("日本語");
    case Lang::Chinese: return QStringLiteral("中文（简体）");
    }
    return {};
}

QString code(Lang lang)
{
    switch (lang) {
    case Lang::English: return QStringLiteral("en");
    case Lang::Indonesian: return QStringLiteral("id");
    case Lang::Sundanese: return QStringLiteral("su");
    case Lang::Javanese: return QStringLiteral("jv");
    case Lang::Arabic: return QStringLiteral("ar");
    case Lang::Japanese: return QStringLiteral("ja");
    case Lang::Chinese: return QStringLiteral("zh");
    }
    return QStringLiteral("en");
}

Lang fromCode(const QString &c, Lang fallback)
{
    for (int i = 0; i < LangCount; ++i) {
        if (code(Lang(i)) == c)
            return Lang(i);
    }
    return fallback;
}

Lang detectSystem()
{
    switch (QLocale::system().language()) {
    case QLocale::Indonesian: return Lang::Indonesian;
    case QLocale::Sundanese: return Lang::Sundanese;
    case QLocale::Javanese: return Lang::Javanese;
    case QLocale::Arabic: return Lang::Arabic;
    case QLocale::Japanese: return Lang::Japanese;
    case QLocale::Chinese: return Lang::Chinese;
    default: return Lang::English;
    }
}

bool isRtl(Lang lang)
{
    return lang == Lang::Arabic;
}

} // namespace Tr
