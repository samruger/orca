#include "store.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QSaveFile>
#include <algorithm>

QJsonDocument JsonFile::read(const QString &path, bool *ok)
{
    *ok = true;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QJsonDocument();
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError) {
        *ok = false;
        return QJsonDocument();
    }
    return doc;
}

bool JsonFile::write(const QString &path, const QJsonDocument &doc, QJsonDocument::JsonFormat format)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(doc.toJson(format));
    return f.commit();
}

QJsonDocument Store::load()
{
    bool ok = false;
    QJsonDocument d = JsonFile::read(path, &ok);
    bad = !ok;
    return d;
}

void Store::save(const QJsonDocument &doc)
{
    if (bad) {
        QFile::remove(path + ".bad");
        QFile::copy(path, path + ".bad");
        bad = false;
    }
    JsonFile::write(path, doc);
}

// ------------------------------------------------------------------ bookmarks

Bookmarks::Bookmarks(const QString &path, QObject *parent) : QObject(parent), Store(path)
{
    for (const auto &v : load().array()) {
        const QJsonObject o = v.toObject();
        const QUrl url(o.value("url").toString());
        if (url.isValid() && find(url) < 0)
            list.append({url, o.value("title").toString()});
    }
}

int Bookmarks::find(const QUrl &url) const
{
    for (int i = 0; i < list.size(); ++i)
        if (list[i].url == url)
            return i;
    return -1;
}

bool Bookmarks::has(const QUrl &url) const { return find(url) >= 0; }

void Bookmarks::toggle(const QUrl &url, const QString &title)
{
    const int i = find(url);
    if (i >= 0)
        list.removeAt(i);
    else
        list.append({url, title.isEmpty() ? url.host() : title});
    write();
}

void Bookmarks::rename(const QUrl &url, const QString &title)
{
    const int i = find(url);
    if (i < 0)
        return;
    list[i].title = title;
    write();
}

void Bookmarks::remove(const QUrl &url)
{
    const int i = find(url);
    if (i < 0)
        return;
    list.removeAt(i);
    write();
}

void Bookmarks::write()
{
    QJsonArray a;
    for (const auto &b : list)
        a.append(QJsonObject{{"url", b.url.toString()}, {"title", b.title}});
    save(QJsonDocument(a));
    emit changed();
}

int Bookmarks::importChromium(const QString &file)
{
    bool ok = false;
    const QJsonObject roots = JsonFile::read(file, &ok).object().value("roots").toObject();
    int added = 0;
    std::function<void(const QJsonObject &)> walk = [&](const QJsonObject &node) {
        if (node.value("type").toString() == "url") {
            const QUrl url(node.value("url").toString());
            if (url.isValid() && find(url) < 0) {
                list.append({url, node.value("name").toString()});
                ++added;
            }
        }
        for (const auto &c : node.value("children").toArray())
            walk(c.toObject());
    };
    for (const auto &key : roots.keys())
        if (roots.value(key).isObject())
            walk(roots.value(key).toObject());
    if (added)
        write();
    return added;
}

// ------------------------------------------------------------------ history

static bool internal(const QUrl &url)
{
    return !url.isValid() || url.isEmpty() || url.scheme() == "orca" || url.scheme() == "about" ||
           url.scheme() == "data" || url.scheme() == "chrome" || url.scheme() == "devtools";
}

// The part of a URL people type: no scheme, no www.
static QString bare(const QUrl &url)
{
    QString s = url.toString(QUrl::RemoveScheme).mid(2);
    if (s.startsWith("www."))
        s = s.mid(4);
    return s;
}

History::History(const QString &path, QObject *parent) : QObject(parent), Store(path)
{
    for (const auto &v : load().array()) {
        const QJsonObject o = v.toObject();
        Visit x{QUrl(o.value("u").toString()), o.value("t").toString(), o.value("n").toInt(1),
                qint64(o.value("l").toDouble())};
        if (!internal(x.url)) {
            visits.insert(x.url.toString(), x);
            newest = std::max(newest, x.last);
        }
    }
    // Saving on every page load would write the whole file each time: wait until things settle.
    later.setSingleShot(true);
    later.setInterval(5000);
    connect(&later, &QTimer::timeout, this, &History::write);
}

History::~History()
{
    if (later.isActive())
        write();
}

void History::visit(const QUrl &url, const QString &title)
{
    if (internal(url))
        return;
    // Strictly later than anything before it, so visits in the same millisecond still have an order.
    newest = std::max(QDateTime::currentMSecsSinceEpoch(), newest + 1);
    Visit &v = visits[url.toString()];
    v.url = url;
    if (!title.isEmpty())
        v.title = title;
    v.count += 1;
    v.last = newest;
    while (visits.size() > CAP) {
        auto oldest = visits.begin();
        for (auto it = visits.begin(); it != visits.end(); ++it)
            if (it->last < oldest->last)
                oldest = it;
        visits.erase(oldest);
    }
    later.start();
}

void History::retitle(const QUrl &url, const QString &title)
{
    auto it = visits.find(url.toString());
    if (it != visits.end() && !title.isEmpty() && it->title != title) {
        it->title = title;
        later.start();
    }
}

QList<Visit> History::suggest(const QString &typed, int n) const
{
    const QString t = typed.trimmed().toLower();
    if (t.isEmpty() || n <= 0)
        return {};
    QList<std::pair<bool, Visit>> hits;
    for (const auto &v : visits) {
        const QString b = bare(v.url).toLower();
        if (b.startsWith(t))
            hits.append({true, v});
        else if (b.contains(t) || v.title.toLower().contains(t))
            hits.append({false, v});
    }
    std::sort(hits.begin(), hits.end(), [](const auto &a, const auto &b) {
        if (a.first != b.first)
            return a.first;
        if (a.second.count != b.second.count)
            return a.second.count > b.second.count;
        return a.second.last > b.second.last;
    });
    QList<Visit> out;
    for (int i = 0; i < hits.size() && i < n; ++i)
        out.append(hits[i].second);
    return out;
}

QList<Visit> History::recent(int n) const
{
    QList<Visit> all = visits.values();
    std::sort(all.begin(), all.end(), [](const Visit &a, const Visit &b) { return a.last > b.last; });
    return all.mid(0, std::max(0, n));
}

void History::remove(const QUrl &url)
{
    if (visits.remove(url.toString()))
        write();
}

void History::clear()
{
    visits.clear();
    write();
}

void History::write()
{
    later.stop();
    QJsonArray a;
    for (const auto &v : visits)
        a.append(QJsonObject{{"u", v.url.toString()}, {"t", v.title}, {"n", v.count}, {"l", double(v.last)}});
    save(QJsonDocument(a));
}

// ------------------------------------------------------------------ sites

Sites::Sites(const QString &path, QObject *parent) : QObject(parent), Store(path), doc(load()) {}

QJsonObject Sites::sites() const { return doc.object(); }

QJsonValue Sites::value(const QString &host, const QString &key) const
{
    return sites().value(host).toObject().value(key);
}

void Sites::set(const QString &host, const QString &key, const QJsonValue &v)
{
    if (host.isEmpty())
        return;
    QJsonObject all = sites();
    QJsonObject one = all.value(host).toObject();
    if (v.isNull() || v.isUndefined())
        one.remove(key);
    else
        one.insert(key, v);
    if (one.isEmpty())
        all.remove(host);
    else
        all.insert(host, one);
    doc = QJsonDocument(all);
    save(doc);
}

double Sites::zoom(const QString &host) const { return value(host, "zoom").toDouble(1.0); }

void Sites::setZoom(const QString &host, double factor)
{
    set(host, "zoom", qFuzzyCompare(factor, 1.0) ? QJsonValue() : QJsonValue(factor));
}

int Sites::permission(const QString &host, int feature) const
{
    return value(host, "perm").toObject().value(QString::number(feature)).toInt(0);
}

void Sites::setPermission(const QString &host, int feature, int answer)
{
    QJsonObject p = value(host, "perm").toObject();
    if (answer == 0)
        p.remove(QString::number(feature));
    else
        p.insert(QString::number(feature), answer);
    set(host, "perm", p.isEmpty() ? QJsonValue() : QJsonValue(p));
}

bool Sites::adsAllowed(const QString &host) const { return value(host, "ads").toBool(false); }
void Sites::setAdsAllowed(const QString &host, bool on) { set(host, "ads", on ? QJsonValue(true) : QJsonValue()); }
bool Sites::neverSave(const QString &host) const { return value(host, "never").toBool(false); }
void Sites::setNeverSave(const QString &host, bool on) { set(host, "never", on ? QJsonValue(true) : QJsonValue()); }
