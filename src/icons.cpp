#include "icons.h"

#include <QByteArray>
#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QString>
#include <QSvgRenderer>

namespace {

// Nama ikon Breeze untuk setiap ikon bawaan. Hanya dipakai sebagai cadangan
// bila ikon tidak punya path SVG bawaan.
const QHash<QString, QString> &breezeNames()
{
    static const QHash<QString, QString> n = {
        {"menu", "application-menu"},
        {"new", "document-new"},
        {"open", "document-open"},
        {"save", "document-save"},
        {"undo", "edit-undo"},
        {"redo", "edit-redo"},
        {"search", "edit-find"},
        {"minimize", "window-minimize"},
        {"maximize", "window-maximize"},
        {"restore", "window-restore"},
        {"close", "window-close"},
        {"plus", "list-add"},
        {"chevron-up", "go-up"},
        {"chevron-down", "go-down"},
        {"arrow-left", "go-previous"},
        {"arrow-right", "go-next"},
    };
    return n;
}

const QHash<QString, QString> &paths()
{
    static const QHash<QString, QString> p = {
        {"menu", "M4 6h16M4 12h16M4 18h16"},
        {"new", "M14 3H7a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V8zM14 3v5h5M12 11v6M9 14h6"},
        {"open", "M3 7a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"},
        {"save", "M5 3h11l4 4v12a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2zM7 3v5h8V3M7 21v-7h10v7"},
        {"undo", "M9 14 4 9l5-5M4 9h10a6 6 0 0 1 0 12h-3"},
        {"redo", "m15 14 5-5-5-5M20 9H10a6 6 0 0 0 0 12h3"},
        {"search", "M10 4a6 6 0 1 0 0 12 6 6 0 0 0 0-12zM15 15l6 6"},
        {"minimize", "M6 12h12"},
        {"maximize", "M6.5 6.5h11v11h-11z"},
        {"restore", "M9.5 9.5h8v8h-8zM6.5 14.5v-8h8"},
        {"close", "M6 6l12 12M18 6 6 18"},
        {"plus", "M12 5v14M5 12h14"},
        {"chevron-up", "m6 15 6-6 6 6"},
        {"chevron-down", "m6 9 6 6 6-6"},
        {"arrow-left", "M9 6 4 12l5 6M20 6l-5 6 5 6"},
        {"arrow-right", "M15 6l5 6-5 6M4 6l5 6-5 6"},
        {"configure", "M4 7h10M18 7h2M4 17h2M10 17h10M14 4v6M8 14v6"},
    };
    return p;
}

// Cache key: name + RGBA colour + logical size. The old cache (if any) that
// used only the icon name returned a pixmap tinted for the previous theme.
QString cacheKey(const QString &name, const QColor &color, int size)
{
    return name + QLatin1Char('|') + color.name(QColor::HexArgb)
           + QLatin1Char('|') + QString::number(size);
}

QPixmap renderPixmap(const QString &path, const QColor &color, int size, qreal opacity)
{
    // Render at 2x and set the device pixel ratio so the icon stays sharp on
    // HiDPI screens and when Qt scales it to the requested button size.
    constexpr qreal kScale = 2.0;
    const int px = qMax(1, qRound(size * kScale));
    const QByteArray svg = QStringLiteral(
                               "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
                               "stroke='%1' stroke-opacity='%2' stroke-width='1.9' stroke-linecap='round' "
                               "stroke-linejoin='round'><path d='%3'/></svg>")
                               .arg(color.name(QColor::HexRgb))
                               .arg(opacity)
                               .arg(path)
                               .toUtf8();

    QSvgRenderer renderer(svg);
    QPixmap pm(px, px);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    renderer.render(&p, QRectF(0, 0, px, px));
    p.end();
    pm.setDevicePixelRatio(kScale);
    return pm;
}

} // namespace

QIcon Icons::make(const QString &name, const QColor &color, int size)
{
    if (size <= 0)
        size = 24;

    const QString key = cacheKey(name, color, size);
    static QHash<QString, QIcon> cache;
    auto cached = cache.constFind(key);
    if (cached != cache.constEnd())
        return cached.value();

    QIcon icon;
    // Use the desktop (Breeze dark) icon theme first, so the icons match the
    // system theme. Fall back to the built-in recoloured SVG only if the
    // desktop theme has no icon for this name.
    const QString themedName = breezeNames().value(name);
    if (!themedName.isEmpty()) {
        QIcon themed = QIcon::fromTheme(themedName);
        if (!themed.isNull()) {
            cache.insert(key, themed);
            return themed;
        }
    }

    const QString d = paths().value(name);
    if (d.isEmpty()) {
        // Unknown name: nothing to do; return an empty icon.
    } else {
        icon.addPixmap(renderPixmap(d, color, size, 1.0), QIcon::Normal, QIcon::Off);
        icon.addPixmap(renderPixmap(d, color, size, 1.0), QIcon::Active, QIcon::Off);
        icon.addPixmap(renderPixmap(d, color, size, 1.0), QIcon::Selected, QIcon::Off);
        // Disabled stays visible: same colour at 40% opacity.
        icon.addPixmap(renderPixmap(d, color, size, 0.4), QIcon::Disabled, QIcon::Off);
    }

    cache.insert(key, icon);
    return icon;
}
