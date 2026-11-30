#include "page.h"

Page::Page(QWebEngineProfile *profile, QObject *parent) : QWebEnginePage(profile, parent) {}

bool Page::opensPanel(WebWindowType type) { return type == WebDialog; }

QWebEnginePage *Page::createWindow(WebWindowType type)
{
    if (opensPanel(type)) {
        auto *panel = new Page(profile(), this);
        emit popup(panel);
        return panel;
    }
    auto *c = new Catcher(profile(), this);
    connect(c, &Catcher::got, this, &Page::wantsUrl);
    return c;
}

Catcher::Catcher(QWebEngineProfile *profile, QObject *parent) : QWebEnginePage(profile, parent)
{
    connect(this, &QWebEnginePage::urlChanged, this, [this](const QUrl &url) {
        if (url.isEmpty() || url == QUrl("about:blank"))
            return;
        emit got(url);
        triggerAction(Stop);
        deleteLater();
    });
}
