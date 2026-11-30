#include "blocklist.h"
#include "chromium.h"
#include <cstdio>
#include "config.h"
#include "downloads.h"
#include "home.h"
#include "identity.h"
#include "input.h"
#include "instance.h"
#include "notify.h"
#include "store.h"
#include "theme.h"
#include "vault.h"
#include "window.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QWebEngineNotification>
#include <QWebEngineProfile>
#include <QWebEngineSettings>

static QList<QUrl> urlsFrom(const QStringList &args, const Config &config)
{
    QList<QUrl> out;
    for (const QString &a : args) {
        if (a.startsWith("--"))
            continue;
        // A path to a file on disk opens as that file; anything else is what the address bar would make of it.
        const QFileInfo fi(a);
        out << (fi.exists() && !a.contains("://") ? QUrl::fromLocalFile(fi.absoluteFilePath()) : Input::resolve(a, config.search));
    }
    return out;
}

int main(int argc, char **argv)
{
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);
    const bool priv = args.contains("--private");

    // A running orca takes the arguments and this process is done: no second browser, no second page.
    const QString name = Instance::nameFor(priv);

    // orca --import-chromium: Chromium's bookmarks and passwords, without opening a window. A running orca does it
    // itself, so its bookmark list in memory never writes over the new ones.
    if (args.contains("--import-chromium")) {
        if (Instance::forward(Instance::nameFor(false), {"--import-chromium"})) {
            printf("Handed to the running orca; it shows what it imported.\n");
            return 0;
        }
        QCoreApplication core(argc, argv);
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/orca";
        Bookmarks bookmarks(dir + "/bookmarks.json");
        KeyringVault vault;
        const auto got = Chromium::importAll(bookmarks, vault, Chromium::profileDir(), Chromium::safeStorage());
        printf("Imported from Chromium: %s\n", qPrintable(Chromium::summary(got)));
        return got.logins < 0 ? 1 : 0;
    }
    if (Instance::forward(name, args))
        return 0;

    QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
    flags += " " + Instance::chromiumFlags().join(' ').toUtf8();
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags.trimmed());
    HomeScheme::registerScheme();

    QApplication app(argc, argv);
    app.setApplicationName("orca");
    app.setDesktopFileName("orca");
    app.setWindowIcon(QIcon::fromTheme("orca"));
    app.setQuitOnLastWindowClosed(true);

    const Config config = Config::load(Config::defaultPath());
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/orca";
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/orca";
    QDir().mkpath(data);
    QDir().mkpath(cache);

    Theme theme;
    Bookmarks bookmarks(data + "/bookmarks.json");
    History history(data + "/history.json");
    Sites sites(data + "/sites.json");
    Downloads downloads(config.downloads);
    KeyringVault vault;

    // A private window keeps nothing: its profile lives in memory and is gone when orca closes.
    QWebEngineProfile *profile = priv ? new QWebEngineProfile() : new QWebEngineProfile("orca");
    if (!priv) {
        profile->setPersistentStoragePath(data + "/profile");
        profile->setCachePath(cache + "/http");
        profile->setPersistentCookiesPolicy(QWebEngineProfile::AllowPersistentCookies);
    }
    profile->setHttpCacheMaximumSize(config.cacheMB * 1024 * 1024);
    profile->setSpellCheckEnabled(false);
    Identity::apply(profile);

    Interceptor interceptor([&sites](const QString &firstParty) { return sites.adsAllowed(firstParty); });
    profile->setUrlRequestInterceptor(&interceptor);
    BlocklistUpdater updater(&interceptor);
    updater.start(cache + "/blocklist.txt", QUrl(config.blocklist));

    HomeScheme home([&] { return Home::html(theme, bookmarks.all(), config.search); });
    profile->installUrlSchemeHandler("orca", &home);

    QObject::connect(profile, &QWebEngineProfile::downloadRequested, &downloads, &Downloads::take);
    QObject::connect(&downloads, &Downloads::finished, [](const QString &path, bool ok) {
        Notify::send(ok ? "Downloaded" : "Download failed", QFileInfo(path).fileName(), ok ? "folder-download" : "dialog-warning");
    });
    profile->setNotificationPresenter([](std::unique_ptr<QWebEngineNotification> n) {
        Notify::send(n->title(), n->message());
        n->show();
    });

    Parts parts;
    parts.config = config;
    parts.theme = &theme;
    parts.bookmarks = &bookmarks;
    parts.history = &history;
    parts.sites = &sites;
    parts.downloads = &downloads;
    parts.interceptor = &interceptor;
    parts.vault = &vault;
    parts.profile = profile;
    parts.priv = priv;
    parts.lastPath = priv ? QString() : data + "/last";

    int code = 0;
    {
        Window window(parts);
        Instance instance;
        instance.listen(name);
        QObject::connect(&instance, &Instance::opened, &window, [&](const QStringList &more) {
            if (more.contains("--import-chromium")) {
                window.importChromium();
                return;
            }
            const auto urls = urlsFrom(more, config);
            if (!urls.isEmpty())
                window.open(urls.last());
            window.show();
            window.raise();
            window.activateWindow();
        });

        QList<QUrl> start = urlsFrom(args, config);
        if (start.isEmpty() && !priv) {
            QFile last(parts.lastPath);
            if (last.open(QIODevice::ReadOnly))
                start << QUrl(QString::fromUtf8(last.readAll()).trimmed());
        }
        window.open(start.isEmpty() || !start.last().isValid() ? QUrl(config.home) : start.last());
        window.show();
        code = app.exec();
    }
    // The pages are gone with the window; only now may the profile they used go.
    profile->setUrlRequestInterceptor(nullptr);
    delete profile;
    return code;
}
