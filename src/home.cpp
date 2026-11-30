#include "home.h"
#include "store.h"
#include "theme.h"
#include <QBuffer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QWebEngineUrlRequestJob>
#include <QWebEngineUrlScheme>

void HomeScheme::registerScheme()
{
    QWebEngineUrlScheme s("orca");
    s.setSyntax(QWebEngineUrlScheme::Syntax::Host);
    s.setFlags(QWebEngineUrlScheme::SecureScheme | QWebEngineUrlScheme::LocalScheme | QWebEngineUrlScheme::LocalAccessAllowed);
    QWebEngineUrlScheme::registerScheme(s);
}

void HomeScheme::requestStarted(QWebEngineUrlRequestJob *job)
{
    if (job->requestUrl().host() != "home") {
        job->fail(QWebEngineUrlRequestJob::UrlNotFound);
        return;
    }
    auto *buf = new QBuffer(job);
    buf->setData(page());
    buf->open(QIODevice::ReadOnly);
    job->reply("text/html", buf);
}

static QString esc(const QString &s) { return s.toHtmlEscaped(); }

QByteArray Home::html(const Theme &t, const QList<Bookmark> &bookmarks, const QString &search)
{
    QString tiles;
    for (int i = 0; i < bookmarks.size() && i < 24; ++i) {
        const auto &b = bookmarks[i];
        const QString host = b.url.host().startsWith("www.") ? b.url.host().mid(4) : b.url.host();
        const QString name = b.title.isEmpty() ? host : b.title;
        tiles += QString(R"(<a class="tile" href="%1"><span class="dot">%2</span><b>%3</b><i>%4</i></a>)")
                     .arg(esc(b.url.toString()), esc(name.left(1).toUpper()), esc(name), esc(host));
    }
    const QString page = QString(R"(<!doctype html><html><head><meta charset="utf-8"><title>Home</title>
<meta name="color-scheme" content="%7">
<style>
:root { --bg: %1; --bg2: %2; --fg: %3; --muted: %4; --accent: %5; }
* { box-sizing: border-box; }
body { margin: 0; min-height: 100vh; background: var(--bg); color: var(--fg); font: 15px system-ui, sans-serif;
       display: flex; flex-direction: column; align-items: center; padding: 14vh 20px 40px; }
h1 { font-weight: 800; letter-spacing: -0.03em; font-size: 40px; margin: 0 0 22px; color: var(--accent); }
form { width: min(640px, 100%); }
input { width: 100%; font: inherit; font-size: 17px; padding: 13px 18px; border-radius: 12px; border: 1px solid var(--bg2);
        background: var(--bg2); color: var(--fg); outline: none; }
input:focus { border-color: var(--accent); }
.tiles { width: min(760px, 100%); display: grid; grid-template-columns: repeat(auto-fill, minmax(140px, 1fr)); gap: 10px; margin-top: 34px; }
.tile { display: flex; flex-direction: column; gap: 3px; padding: 12px; border-radius: 12px; background: var(--bg2);
        color: var(--fg); text-decoration: none; min-width: 0; }
.tile:hover { outline: 1px solid var(--accent); }
.tile b { font-weight: 600; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.tile i { font-style: normal; font-size: 12px; color: var(--muted); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.dot { width: 28px; height: 28px; border-radius: 50%; background: var(--accent); color: var(--bg); display: grid; place-items: center;
       font-weight: 800; margin-bottom: 6px; }
.none { color: var(--muted); margin-top: 30px; }
</style></head><body>
<h1>orca</h1>
<form id="f"><input id="q" autofocus placeholder="Search or type an address" autocomplete="off"></form>
%6
<script>
const tmpl = %8;
document.getElementById("f").addEventListener("submit", e => {
  e.preventDefault();
  const q = document.getElementById("q").value.trim();
  if (q) location.href = tmpl.replace("%s", encodeURIComponent(q));
});
</script></body></html>)")
                             .arg(t.bg.name(), t.bg2.name(), t.fg.name(), t.muted.name(), t.accent.name(),
                                  tiles.isEmpty() ? QString(R"(<p class="none">Bookmarks you star show up here.</p>)")
                                                  : "<div class=\"tiles\">" + tiles + "</div>",
                                  t.dark ? "dark" : "light",
                                  QString::fromUtf8(QJsonDocument(QJsonArray{search}).toJson(QJsonDocument::Compact)).mid(1).chopped(1));
    return page.toUtf8();
}
