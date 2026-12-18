#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

// Small built-in icon set (24x24 stroke icons rendered from inline SVG).
// Icons are recoloured per theme, so no image assets are needed.
namespace Icons {

// size is the logical icon edge in pixels. The result is cached by
// name + colour + size, so changing the theme always yields a new icon.
QIcon make(const QString &name, const QColor &color, int size = 24);

} // namespace Icons
