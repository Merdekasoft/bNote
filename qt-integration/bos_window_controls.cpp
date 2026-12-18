#include "bos_window_controls.h"

#include <QColor>
#include <QDir>
#include <QImage>
#include <QEvent>
#include <QFile>
#include <QFileSystemWatcher>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QSettings>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QTimer>
#include <QWindow>

// Resource Qt pada pustaka statis harus diinisialisasi dari luar namespace.
static void bosInitResources() { Q_INIT_RESOURCE(bos_resources); }

namespace bos {

namespace {
const QString kAuroraePrefix = QStringLiteral("__aurorae__svg__");
const QString kFallbackName = QStringLiteral("BOSWin");
const QString kFallbackDir = QStringLiteral(":/bos/BOSWin");
const QStringList kKinds = {QStringLiteral("close"), QStringLiteral("minimize"),
                            QStringLiteral("maximize"), QStringLiteral("restore")};

QString themeDirectory(const QString &name)
{
    const QStringList dirs = QStandardPaths::locateAll(
        QStandardPaths::GenericDataLocation, QStringLiteral("aurorae/themes/") + name,
        QStandardPaths::LocateDirectory);
    for (const QString &dir : dirs) {
        if (QFile::exists(dir + QStringLiteral("/close.svg"))) {
            return dir;
        }
    }
    return QString();
}

// Varian gelap untuk titlebar gelap: tombol tema terang (mis. BOSWin) diubah
// kecerlangannya, bentuk dan warna aksen (merah pada close) tetap seperti tema.
QImage darkButtonImage(const QImage &source)
{
    QImage img = source.convertToFormat(QImage::Format_ARGB32);

    // Tebak kecerahan tombol dari rata-rata warna opaknya.
    double r = 0, g = 0, b = 0, weight = 0;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const int a = qAlpha(line[x]);
            if (a < 16) continue;
            const double w = a / 255.0;
            r += qRed(line[x]) * w;
            g += qGreen(line[x]) * w;
            b += qBlue(line[x]) * w;
            weight += w;
        }
    }
    if (weight <= 0)
        return img;

    const QColor average = QColor::fromRgbF(r / weight / 255.0, g / weight / 255.0,
                                           b / weight / 255.0);
    const float sat = average.hsvSaturationF();
    const float val = average.valueF();
    // Tombol berwarna (mis. merah saat hover close) atau sudah gelap: biarkan.
    if (sat > 0.2f || val < 0.6f)
        return img;

    for (int y = 0; y < img.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            if (qAlpha(line[x]) < 16) continue;
            QColor c = QColor::fromRgba(line[x]);
            const float s = c.hsvSaturationF();
            if (s > 0.25f) continue;  // glyf/warna aksen: biarkan
            const float hue = c.hueF() < 0 ? 0.0f : c.hueF();
            const float darkValue = 0.09f + 0.75f * (1.0f - c.valueF());
            c.setHsvF(hue, s * 0.8f, darkValue, c.alphaF());
            line[x] = c.rgba();
        }
    }
    return img;
}
}  // namespace

// ------------------------------------------------------------------ ThemeSource

QString ThemeSource::kwinrcPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/kwinrc");
}

ThemeSource &ThemeSource::instance()
{
    static ThemeSource source;
    return source;
}

ThemeSource::ThemeSource()
    : m_watcher(new QFileSystemWatcher(this))
    , m_debounce(new QTimer(this))
{
    bosInitResources();
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(200);
    connect(m_debounce, &QTimer::timeout, this, &ThemeSource::reload);

    auto schedule = [this]() {
        // KDE menulis config dengan rename atomik, sehingga watch hilang dan harus dipasang ulang.
        if (QFile::exists(kwinrcPath()) && !m_watcher->files().contains(kwinrcPath())) {
            m_watcher->addPath(kwinrcPath());
        }
        m_debounce->start();
    };
    connect(m_watcher, &QFileSystemWatcher::fileChanged, this, schedule);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, schedule);

    if (QFile::exists(kwinrcPath())) {
        m_watcher->addPath(kwinrcPath());
    }
    reload();
}

void ThemeSource::reload()
{
    // 1) Tema dekorasi yang sedang dipakai KWin dan susunan tombolnya
    QString name;
    QString order = QStringLiteral("IAX");
    if (QFile::exists(kwinrcPath())) {
        QSettings kwin(kwinrcPath(), QSettings::IniFormat);
        kwin.beginGroup(QStringLiteral("org.kde.kdecoration2"));
        const QString theme = kwin.value(QStringLiteral("theme")).toString();
        if (theme.startsWith(kAuroraePrefix)) {
            name = theme.mid(kAuroraePrefix.size());
        }
        if (kwin.contains(QStringLiteral("ButtonsOnRight"))) {
            order = kwin.value(QStringLiteral("ButtonsOnRight")).toStringList().join(QString());
        }
        kwin.endGroup();
    }

    // 2) Cari foldernya; kalau bukan tema Aurorae atau belum terpasang, pakai salinan tertanam
    QString dir = name.isEmpty() ? QString() : themeDirectory(name);
    if (dir.isEmpty()) {
        name = kFallbackName;
        dir = themeDirectory(name);
    }
    if (dir.isEmpty()) {
        dir = kFallbackDir;
    }

    // 3) Ukuran tombol dan jarak dari <tema>rc
    Metrics metrics;
    const QString rcFile = dir + QLatin1Char('/') + name + QStringLiteral("rc");
    if (QFile::exists(rcFile)) {
        QSettings rc(rcFile, QSettings::IniFormat);
        rc.beginGroup(QStringLiteral("Layout"));
        metrics.buttonSize = rc.value(QStringLiteral("ButtonWidth"), metrics.buttonSize).toInt();
        metrics.spacing = rc.value(QStringLiteral("ButtonSpacing"), metrics.spacing).toInt();
        rc.endGroup();
    }

    // 4) Muat SVG tombol
    qDeleteAll(m_renderers);
    m_renderers.clear();
    for (const QString &kind : kKinds) {
        auto *renderer = new QSvgRenderer(dir + QLatin1Char('/') + kind + QStringLiteral(".svg"), this);
        if (renderer->isValid()) {
            m_renderers.insert(kind, renderer);
        } else {
            delete renderer;
        }
    }

    // pantau folder tema supaya perubahan file SVG langsung terlihat
    if (!m_watcher->directories().isEmpty()) {
        m_watcher->removePaths(m_watcher->directories());
    }
    if (!dir.startsWith(QLatin1Char(':'))) {
        m_watcher->addPath(dir);
    }

    m_name = name;
    m_order = order;
    m_metrics = metrics;
    emit changed();
}

// ------------------------------------------------------------------ WindowButton

WindowButton::WindowButton(Kind kind, QWidget *parent)
    : QAbstractButton(parent)
    , m_kind(kind)
{
    setCursor(Qt::ArrowCursor);
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_Hover, true);
    const int size = ThemeSource::instance().metrics().buttonSize;
    setFixedSize(size, size);
    connect(&ThemeSource::instance(), &ThemeSource::changed, this, [this]() {
        const int s = ThemeSource::instance().metrics().buttonSize;
        setFixedSize(s, s);
        update();
    });
}

QSize WindowButton::sizeHint() const
{
    const int size = ThemeSource::instance().metrics().buttonSize;
    return QSize(size, size);
}

void WindowButton::setMaximized(bool maximized)
{
    if (m_maximized != maximized) {
        m_maximized = maximized;
        update();
    }
}

void WindowButton::setWindowActive(bool active)
{
    if (m_active != active) {
        m_active = active;
        update();
    }
}

void WindowButton::enterEvent(QEnterEvent *event)
{
    m_hover = true;
    update();
    QAbstractButton::enterEvent(event);
}

void WindowButton::leaveEvent(QEvent *event)
{
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(event);
}

void WindowButton::paintEvent(QPaintEvent *)
{
    QString kind;
    switch (m_kind) {
    case Minimize: kind = QStringLiteral("minimize"); break;
    case Maximize: kind = m_maximized ? QStringLiteral("restore") : QStringLiteral("maximize"); break;
    case Close: kind = QStringLiteral("close"); break;
    }
    QSvgRenderer *renderer = ThemeSource::instance().renderer(kind);
    if (!renderer) {
        return;
    }
    // Nama elemen sama dengan yang dipakai Aurorae
    const char *id = "active-center";
    if (!isEnabled()) {
        id = "deactivated-center";
    } else if (isDown()) {
        id = "pressed-center";
    } else if (m_hover) {
        id = "hover-center";
    } else if (!m_active) {
        id = "inactive-center";
    }
    // Render ke gambar dulu supaya warnanya bisa digelapkan tanpa mengubah
    // geometri SVG dari tema.
    const qreal dpr = devicePixelRatioF();
    QImage image(QSize(qRound(width() * dpr), qRound(height() * dpr)),
                 QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    {
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        renderer->render(&p, QString::fromLatin1(id), QRectF(rect()));
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.drawImage(QPointF(0, 0), darkButtonImage(image));
}

// ------------------------------------------------------------------ WindowControls

WindowControls::WindowControls(QWidget *parent)
    : QWidget(parent)
    , m_layout(new QHBoxLayout(this))
{
    m_layout->setContentsMargins(0, 0, 0, 0);
    connect(&ThemeSource::instance(), &ThemeSource::changed, this, &WindowControls::rebuild);
    rebuild();
}

void WindowControls::rebuild()
{
    qDeleteAll(m_buttons);
    m_buttons.clear();
    m_layout->setSpacing(ThemeSource::instance().metrics().spacing);

    for (const QChar letter : ThemeSource::instance().buttonOrder()) {
        WindowButton *button = nullptr;
        if (letter == QLatin1Char('I')) {
            button = new WindowButton(WindowButton::Minimize, this);
            connect(button, &QAbstractButton::clicked, this, [this]() {
                if (QWidget *w = window()) w->showMinimized();
            });
        } else if (letter == QLatin1Char('A')) {
            button = new WindowButton(WindowButton::Maximize, this);
            connect(button, &QAbstractButton::clicked, this, [this]() {
                if (QWidget *w = window()) {
                    w->isMaximized() ? w->showNormal() : w->showMaximized();
                }
            });
        } else if (letter == QLatin1Char('X')) {
            button = new WindowButton(WindowButton::Close, this);
            connect(button, &QAbstractButton::clicked, this, [this]() {
                if (QWidget *w = window()) w->close();
            });
        }
        if (button) {
            m_layout->addWidget(button);
            m_buttons.append(button);
        }
    }
    syncState();
}

void WindowControls::syncState()
{
    QWidget *w = window();
    const bool active = w ? w->isActiveWindow() : true;
    const bool maximized = w ? (w->isMaximized() || w->isFullScreen()) : false;
    for (WindowButton *button : std::as_const(m_buttons)) {
        button->setWindowActive(active);
        button->setMaximized(maximized);
    }
}

void WindowControls::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_window != window()) {
        if (m_window) m_window->removeEventFilter(this);
        m_window = window();
        if (m_window) m_window->installEventFilter(this);
    }
    syncState();
}

bool WindowControls::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_window) {
        switch (event->type()) {
        case QEvent::WindowStateChange:
        case QEvent::WindowActivate:
        case QEvent::WindowDeactivate:
        case QEvent::ActivationChange:
            syncState();
            break;
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

// ------------------------------------------------------------------ TitleBarDragFilter

TitleBarDragFilter::TitleBarDragFilter(QWidget *titleBar)
    : QObject(titleBar)
    , m_titleBar(titleBar)
{
    titleBar->installEventFilter(this);
}

bool TitleBarDragFilter::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != m_titleBar) {
        return false;
    }
    QWidget *top = m_titleBar->window();
    if (event->type() == QEvent::MouseButtonPress) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton && top && top->windowHandle() && !top->isFullScreen()) {
            return top->windowHandle()->startSystemMove();
        }
    } else if (event->type() == QEvent::MouseButtonDblClick) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::LeftButton && top) {
            top->isMaximized() ? top->showNormal() : top->showMaximized();
            return true;
        }
    }
    return false;
}

}  // namespace bos
