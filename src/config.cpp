#include "config.h"
#include "store.h"
#include <QDir>
#include <QJsonObject>
#include <QStandardPaths>

QString Config::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/orca/config.json";
}

Config Config::load(const QString &path)
{
    Config c;
    c.downloads = QDir::homePath() + "/Downloads";
    bool ok = false;
    const QJsonObject o = JsonFile::read(path, &ok).object();
    auto text = [&](const char *key, QString &into) {
        if (o.value(key).isString() && !o.value(key).toString().isEmpty())
            into = o.value(key).toString();
    };
    text("home", c.home);
    text("search", c.search);
    text("downloads", c.downloads);
    text("blocklist", c.blocklist);
    if (o.value("cacheMB").isDouble() && o.value("cacheMB").toInt() > 0)
        c.cacheMB = o.value("cacheMB").toInt();
    if (c.downloads.startsWith("~/"))
        c.downloads = QDir::homePath() + c.downloads.mid(1);
    return c;
}
