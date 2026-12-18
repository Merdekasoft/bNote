// Tombol jendela BOS untuk aplikasi Qt 6 yang memakai titlebar sendiri (frameless).
//
// Tombol digambar dari file SVG dekorasi Aurorae yang sama dengan yang dipakai KWin
// (~/.local/share/aurorae/themes/<nama>/*.svg), sehingga bentuk, ukuran, jarak, urutan, dan
// warna tombol selalu sama dengan jendela aplikasi lain. Saat tema dekorasi diganti di
// System Settings, tombol ikut berubah tanpa memulai ulang aplikasi.
// Bila tema belum terpasang, dipakai salinan BOSWin yang tertanam di aplikasi (resource Qt).
#pragma once

#include <QAbstractButton>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QWidget>

class QHBoxLayout;
class QFileSystemWatcher;
class QSvgRenderer;
class QTimer;

namespace bos {

struct Metrics {
    int buttonSize = 22;  // ButtonWidth/ButtonHeight pada <tema>rc
    int spacing = 6;      // ButtonSpacing pada <tema>rc
};

// Sumber tema (singleton): membaca kwinrc + folder tema Aurorae, memantau perubahan.
class ThemeSource : public QObject {
    Q_OBJECT
public:
    static ThemeSource &instance();

    QString decorationName() const { return m_name; }
    Metrics metrics() const { return m_metrics; }
    QString buttonOrder() const { return m_order; }  // huruf KWin: I=minimize A=maximize X=close
    // kind: "close", "minimize", "maximize", "restore"; nullptr bila tidak ditemukan
    QSvgRenderer *renderer(const QString &kind) const { return m_renderers.value(kind); }

signals:
    void changed();

private:
    ThemeSource();
    void reload();
    static QString kwinrcPath();

    QString m_name;
    QString m_order = QStringLiteral("IAX");
    Metrics m_metrics;
    QHash<QString, QSvgRenderer *> m_renderers;
    QFileSystemWatcher *m_watcher;
    QTimer *m_debounce;
};

class WindowButton : public QAbstractButton {
    Q_OBJECT
public:
    enum Kind { Minimize, Maximize, Close };
    explicit WindowButton(Kind kind, QWidget *parent = nullptr);

    Kind kind() const { return m_kind; }
    void setMaximized(bool maximized);
    void setWindowActive(bool active);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    Kind m_kind;
    bool m_hover = false;
    bool m_maximized = false;
    bool m_active = true;
};

// Deretan tombol minimize/maximize/close. Taruh di titlebar buatan sendiri.
class WindowControls : public QWidget {
    Q_OBJECT
public:
    explicit WindowControls(QWidget *parent = nullptr);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    void rebuild();
    void syncState();

    QHBoxLayout *m_layout;
    QList<WindowButton *> m_buttons;
    QPointer<QWidget> m_window;
};

// Filter untuk area titlebar: seret = pindahkan jendela (dikelola compositor, jalan di X11 dan
// Wayland), klik dua kali = maximize/restore.
class TitleBarDragFilter : public QObject {
    Q_OBJECT
public:
    explicit TitleBarDragFilter(QWidget *titleBar);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QPointer<QWidget> m_titleBar;
};

}  // namespace bos
