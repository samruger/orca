#pragma once
#include <QColor>
#include <QIcon>
#include <QString>

// The toolbar's icons, drawn from SVG in the theme's colors, so they follow a theme change.
namespace Icons {
QIcon get(const QString &name, const QColor &color, const QColor &badge = QColor());
}
