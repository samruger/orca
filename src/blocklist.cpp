#include "blocklist.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QNetworkReply>
#include <QSaveFile>

int Blocklist::load(const QString &text)
{
    static const QSet<QString> skip = {"localhost", "localhost.localdomain", "local", "broadcasthost", "ip6-localhost",
                                       "ip6-loopback", "0.0.0.0", "ip6-localnet", "ip6-mcastprefix", "ip6-allnodes",
                                       "ip6-allrouters", "ip6-allhosts"};
    int n = 0;
    for (QStringView line : QStringView(text).split(u'\n')) {
        const qsizetype hash = line.indexOf(u'#');
        if (hash >= 0)
            line = line.left(hash);
        const auto words = line.trimmed().split(u' ', Qt::SkipEmptyParts);
        QList<QStringView> parts;
        for (auto w : words)
            for (auto t : w.split(u'\t', Qt::SkipEmptyParts))
                parts << t;
        // "address host [host…]": every name after the address is a blocked domain.
        for (qsizetype i = 1; i < parts.size(); ++i) {
            const QString d = parts[i].toString().toLower();
            if (skip.contains(d) || !d.contains(u'.'))
                continue;
            if (!domains.contains(d)) {
                domains.insert(d);
                ++n;
            }
        }
    }
    return n;
}

bool Blocklist::blocks(const QString &host) const
{
    if (domains.isEmpty() || host.isEmpty())
        return false;
    QString h = host.toLower();
    // Walk up the parents (a.b.ads.com, b.ads.com, ads.com) but never test a bare top-level name.
    while (h.contains(u'.')) {
        if (domains.contains(h))
            return true;
        h = h.mid(h.indexOf(u'.') + 1);
    }
    return false;
}

void Interceptor::interceptRequest(QWebEngineUrlRequestInfo &info)
{
    // A page asked for by name always loads: only what it pulls in is blocked.
    if (info.resourceType() == QWebEngineUrlRequestInfo::ResourceTypeMainFrame)
        return;
    auto l = std::atomic_load(&list);
    if (!l)
        return;
    const QString host = info.requestUrl().host();
    if (!l->blocks(host))
        return;
    if (allowed && allowed(info.firstPartyUrl().host()))
        return;
    info.block(true);
    ++blocked;
}

void BlocklistUpdater::start(const QString &cachePath, const QUrl &source, int maxAgeDays)
{
    QFile f(cachePath);
    if (f.open(QIODevice::ReadOnly))
        apply(f.readAll());
    const QFileInfo fi(cachePath);
    if (fi.exists() && fi.lastModified().daysTo(QDateTime::currentDateTime()) < maxAgeDays)
        return;
    QNetworkReply *r = net.get(QNetworkRequest(source));
    connect(r, &QNetworkReply::finished, this, [this, r, cachePath] {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError)
            return;
        const QByteArray text = r->readAll();
        Blocklist probe;
        if (probe.load(QString::fromUtf8(text)) < 1000)     // a short answer is an error page, not a list
            return;
        QDir().mkpath(QFileInfo(cachePath).absolutePath());
        QSaveFile out(cachePath);
        if (out.open(QIODevice::WriteOnly)) {
            out.write(text);
            out.commit();
        }
        apply(text);
    });
}

void BlocklistUpdater::apply(const QByteArray &text)
{
    auto l = std::make_shared<Blocklist>();
    const int n = l->load(QString::fromUtf8(text));
    target->setList(l);
    emit updated(n);
}
