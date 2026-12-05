#include "icons.h"
#include <QGuiApplication>
#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>

namespace Icons {

// Outline icons on a 24-unit grid, stroked in the color given.
static const QHash<QString, QString> &paths()
{
    static const QHash<QString, QString> p = {
        {"back", R"(<path d="M15 18l-6-6 6-6"/>)"},
        {"forward", R"(<path d="M9 18l6-6-6-6"/>)"},
        {"reload", R"(<path d="M20 11a8 8 0 1 0-2.3 5.7"/><path d="M20 4v7h-7"/>)"},
        {"stop", R"(<path d="M6 6l12 12M18 6L6 18"/>)"},
        {"home", R"(<path d="M3 11l9-7 9 7"/><path d="M5 10v10h5v-6h4v6h5V10"/>)"},
        {"star", R"(<path d="M12 3l2.8 5.8 6.2.9-4.5 4.4 1 6.3L12 17.4 6.5 20.4l1-6.3L3 9.7l6.2-.9z"/>)"},
        {"star-on", R"(<path fill="currentColor" d="M12 3l2.8 5.8 6.2.9-4.5 4.4 1 6.3L12 17.4 6.5 20.4l1-6.3L3 9.7l6.2-.9z"/>)"},
        {"bookmarks", R"(<path d="M6 3h12v18l-6-4-6 4z"/>)"},
        {"claude", R"(<path d="M12 3.5l1.9 6.6 6.6 1.9-6.6 1.9L12 20.5l-1.9-6.6L3.5 12l6.6-1.9z"/>)"},
        {"history", R"(<path d="M3.5 12a8.5 8.5 0 1 0 2.6-6.1"/><path d="M3 4v5h5"/><path d="M12 7.5V12l3 2"/>)"},
        {"download", R"(<path d="M12 4v11"/><path d="M7 10l5 5 5-5"/><path d="M5 20h14"/>)"},
        {"menu", R"(<circle cx="12" cy="5" r="1.2"/><circle cx="12" cy="12" r="1.2"/><circle cx="12" cy="19" r="1.2"/>)"},
        {"lock", R"(<rect x="5" y="11" width="14" height="10" rx="2"/><path d="M8 11V8a4 4 0 0 1 8 0v3"/>)"},
        {"warning", R"(<path d="M12 3l10 18H2z"/><path d="M12 10v5M12 18v.5"/>)"},
        {"info", R"(<circle cx="12" cy="12" r="9"/><path d="M12 11v6M12 7.5v.5"/>)"},
        {"key", R"(<circle cx="8" cy="15" r="4"/><path d="M11 12l9-9M17 6l3 3M15 8l2 2"/>)"},
        {"close", R"(<path d="M7 7l10 10M17 7L7 17"/>)"},
        {"up", R"(<path d="M6 15l6-6 6 6"/>)"},
        {"down", R"(<path d="M6 9l6 6 6-6"/>)"},
        {"folder", R"(<path d="M3 6h6l2 2h10v11H3z"/>)"},
    };
    return p;
}

QIcon get(const QString &name, const QColor &color, const QColor &badge)
{
    const QString svg = QString(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" )"
                                R"(stroke="%1" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" color="%1">%2</svg>)")
                            .arg(color.name(), paths().value(name));
    QSvgRenderer r(svg.toUtf8());
    const qreal dpr = qGuiApp ? qGuiApp->devicePixelRatio() : 1.0;
    QIcon icon;
    for (int size : {16, 18, 20, 24}) {
        QPixmap pm(QSize(size, size) * dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        r.render(&p);
        if (badge.isValid()) {                       // a dot in the corner: something is going on
            p.setPen(Qt::NoPen);
            p.setBrush(badge);
            const qreal d = pm.width() * 0.36;
            p.drawEllipse(QRectF(pm.width() - d, 0, d, d));
        }
        p.end();
        pm.setDevicePixelRatio(dpr);
        icon.addPixmap(pm);
    }
    return icon;
}

}
