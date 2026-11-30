#pragma once
#include <QUrl>
#include <QWebEnginePage>

// orca's one page. Anything that asks for a new tab or window loads here instead, so there is never a second page
// process. The one exception is a sign-in popup: the page that opened it waits to hear back from it, so it gets a
// temporary panel over the page instead of replacing it.
class Page : public QWebEnginePage {
    Q_OBJECT
public:
    explicit Page(QWebEngineProfile *profile, QObject *parent = nullptr);
    // A script's window.open with popup features (a size, no toolbar) is the only kind that opens a panel.
    static bool opensPanel(WebWindowType type);

signals:
    void wantsUrl(const QUrl &url);     // a new tab or window was asked for: load this here
    void popup(Page *panel);            // a sign-in style popup, to be shown over the page and closed after

protected:
    QWebEnginePage *createWindow(WebWindowType type) override;
};

// The stand-in page a new-tab request is given. It never shows: the moment it learns where it is going, it
// hands the URL on and goes away.
class Catcher : public QWebEnginePage {
    Q_OBJECT
public:
    explicit Catcher(QWebEngineProfile *profile, QObject *parent = nullptr);

signals:
    void got(const QUrl &url);
};
