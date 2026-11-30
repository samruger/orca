#include <QtTest>
#include "input.h"
#include "blocklist.h"
#include "config.h"
#include "store.h"
#include "downloads.h"

static const QString SEARCH = "https://duckduckgo.com/?q=%s";

class Tests : public QObject {
    Q_OBJECT
private slots:
    void resolve_data();
    void resolve();
    void blocklist_parses_hosts();
    void blocklist_blocks_subdomains();
    void blocklist_empty_blocks_nothing();
    void config_defaults_on_missing_and_bad();
    void config_reads_values();
    void bookmarks_toggle_persist_rename();
    void bookmarks_import_chromium();
    void history_suggest_order();
    void history_cap_and_clear();
    void history_skips_internal();
    void sites_persist();
    void store_corrupt_file_kept_as_bad();
    void unique_name_cases();
};

void Tests::resolve_data()
{
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("url");
    QTest::newRow("host") << "example.com" << "https://example.com";
    QTest::newRow("host path") << "example.com/a?b=1" << "https://example.com/a?b=1";
    QTest::newRow("scheme") << "http://x.org" << "http://x.org";
    QTest::newRow("localhost") << "localhost:8080" << "http://localhost:8080";
    QTest::newRow("ip") << "192.168.0.77:8096" << "http://192.168.0.77:8096";
    QTest::newRow("words") << "hello world" << "https://duckduckgo.com/?q=hello%20world";
    QTest::newRow("c++") << "c++" << "https://duckduckgo.com/?q=c%2B%2B";
    QTest::newRow("letters tld") << "what.is" << "https://what.is";
    QTest::newRow("file") << "file:///tmp/a.html" << "file:///tmp/a.html";
    QTest::newRow("orca") << "orca://home" << "orca://home";
    QTest::newRow("trimmed") << "  example.com  " << "https://example.com";
    QTest::newRow("digit tld is a search") << "1.5" << "https://duckduckgo.com/?q=1.5";
    QTest::newRow("question") << "what is c++?" << "https://duckduckgo.com/?q=what%20is%20c%2B%2B%3F";
}

void Tests::resolve()
{
    QFETCH(QString, typed);
    QFETCH(QString, url);
    QCOMPARE(Input::resolve(typed, SEARCH).toString(QUrl::FullyEncoded), url);
}

void Tests::blocklist_parses_hosts()
{
    Blocklist b;
    const int n = b.load("# a hosts file\n"
                         "127.0.0.1 localhost\n"
                         "127.0.0.1 localhost.localdomain\n"
                         "::1 localhost\n"
                         "0.0.0.0 0.0.0.0\n"
                         "\n"
                         "0.0.0.0 Ads.Example.com\n"
                         "0.0.0.0 tracker.net # a comment\n"
                         "0.0.0.0\tdouble.click.org\n"
                         "   # indented comment\n"
                         "0.0.0.0 broadcasthost\n");
    QCOMPARE(n, 3);
    QCOMPARE(b.size(), 3);
    QVERIFY(b.blocks("ads.example.com"));
    QVERIFY(b.blocks("tracker.net"));
    QVERIFY(b.blocks("double.click.org"));
    QVERIFY(!b.blocks("localhost"));
}

void Tests::blocklist_blocks_subdomains()
{
    Blocklist b;
    b.load("0.0.0.0 ads.com\n");
    QVERIFY(b.blocks("ads.com"));
    QVERIFY(b.blocks("x.ads.com"));
    QVERIFY(b.blocks("a.b.ADS.com"));
    QVERIFY(!b.blocks("notads.com"));
    QVERIFY(!b.blocks("com"));
    QVERIFY(!b.blocks("ads.com.evil.org"));
    QVERIFY(!b.blocks(""));
}

void Tests::blocklist_empty_blocks_nothing()
{
    Blocklist b;
    QVERIFY(!b.blocks("ads.com"));
    QCOMPARE(b.load(""), 0);
}

static void put(const QString &path, const QByteArray &text)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(text);
}

static QByteArray get(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void Tests::config_defaults_on_missing_and_bad()
{
    QTemporaryDir d;
    Config c = Config::load(d.filePath("none.json"));
    QCOMPARE(c.search, QString("https://duckduckgo.com/?q=%s"));
    QCOMPARE(c.home, QString("orca://home"));
    QCOMPARE(c.downloads, QDir::homePath() + "/Downloads");
    QCOMPARE(c.cacheMB, 200);
    QCOMPARE(c.blocklist, QString("https://raw.githubusercontent.com/StevenBlack/hosts/master/hosts"));
    put(d.filePath("bad.json"), "{ not json");
    c = Config::load(d.filePath("bad.json"));
    QCOMPARE(c.cacheMB, 200);
    QCOMPARE(get(d.filePath("bad.json")), QByteArray("{ not json"));
}

void Tests::config_reads_values()
{
    QTemporaryDir d;
    put(d.filePath("c.json"), R"({"search": "https://www.google.com/search?q=%s", "cacheMB": 50, "junk": 1, "home": 7})");
    const Config c = Config::load(d.filePath("c.json"));
    QCOMPARE(c.search, QString("https://www.google.com/search?q=%s"));
    QCOMPARE(c.cacheMB, 50);
    QCOMPARE(c.home, QString("orca://home"));               // a value of the wrong type is ignored
}

void Tests::bookmarks_toggle_persist_rename()
{
    QTemporaryDir d;
    const QUrl a("https://a.org/"), b("https://b.org/x");
    {
        Bookmarks bm(d.filePath("bookmarks.json"));
        QSignalSpy changed(&bm, &Bookmarks::changed);
        bm.toggle(a, "A");
        bm.toggle(b, "B");
        QVERIFY(bm.has(a));
        bm.toggle(a, "A");
        QVERIFY(!bm.has(a));
        bm.toggle(a, "A again");
        bm.rename(b, "Bee");
        QCOMPARE(changed.count(), 5);
    }
    Bookmarks again(d.filePath("bookmarks.json"));
    const auto all = again.all();
    QCOMPARE(all.size(), 2);
    QCOMPARE(all[0].url, b);
    QCOMPARE(all[0].title, QString("Bee"));
    QCOMPARE(all[1].title, QString("A again"));
    again.remove(b);
    QCOMPARE(Bookmarks(d.filePath("bookmarks.json")).all().size(), 1);
}

void Tests::bookmarks_import_chromium()
{
    QTemporaryDir d;
    put(d.filePath("Bookmarks"), R"({"roots": {
        "bookmark_bar": {"type": "folder", "children": [
            {"type": "url", "name": "Wiki", "url": "https://en.wikipedia.org/"},
            {"type": "folder", "name": "Deep", "children": [
                {"type": "url", "name": "Arch", "url": "https://archlinux.org/"}]}]},
        "other": {"type": "folder", "children": [{"type": "url", "name": "Dupe", "url": "https://mine.org/"}]},
        "synced": {"type": "folder", "children": []}}, "version": 1})");
    Bookmarks bm(d.filePath("bookmarks.json"));
    bm.toggle(QUrl("https://mine.org/"), "Mine");
    QCOMPARE(bm.importChromium(d.filePath("Bookmarks")), 2);
    QCOMPARE(bm.all().size(), 3);
    QCOMPARE(bm.importChromium(d.filePath("Bookmarks")), 0);
    QCOMPARE(bm.importChromium(d.filePath("missing")), 0);
}

void Tests::history_suggest_order()
{
    QTemporaryDir d;
    History h(d.filePath("history.json"));
    h.visit(QUrl("https://www.github.com/"), "GitHub");
    h.visit(QUrl("https://news.ycombinator.com/"), "Hacker News");
    h.visit(QUrl("https://gitlab.com/"), "GitLab");
    h.visit(QUrl("https://gitlab.com/"), "GitLab");
    h.visit(QUrl("https://example.com/digital"), "about git");
    const auto s = h.suggest("git", 8);
    QCOMPARE(s.size(), 3);
    QCOMPARE(s[0].url, QUrl("https://gitlab.com/"));         // a prefix, and visited twice
    QCOMPARE(s[1].url, QUrl("https://www.github.com/"));     // a prefix once www. is dropped
    QCOMPARE(s[2].url, QUrl("https://example.com/digital")); // a match inside, not at the start
    QCOMPARE(s[0].count, 2);
    QCOMPARE(h.suggest("HACKER", 8).size(), 1);
    QCOMPARE(h.suggest("git", 1).size(), 1);
}

void Tests::history_cap_and_clear()
{
    QTemporaryDir d;
    {
        History h(d.filePath("history.json"));
        for (int i = 0; i < 5010; ++i)
            h.visit(QUrl(QString("https://site%1.org/").arg(i)), "");
        QCOMPARE(h.size(), 5000);
        QCOMPARE(h.suggest("site0.org", 8).size(), 0);       // the oldest went first
        QCOMPARE(h.suggest("site5009", 8).size(), 1);
    }
    History again(d.filePath("history.json"));
    QCOMPARE(again.size(), 5000);
    again.clear();
    QCOMPARE(History(d.filePath("history.json")).size(), 0);
}

void Tests::history_skips_internal()
{
    QTemporaryDir d;
    History h(d.filePath("history.json"));
    h.visit(QUrl("orca://home"), "Home");
    h.visit(QUrl("about:blank"), "");
    h.visit(QUrl(), "");
    QCOMPARE(h.size(), 0);
}

void Tests::sites_persist()
{
    QTemporaryDir d;
    {
        Sites s(d.filePath("sites.json"));
        QCOMPARE(s.zoom("a.org"), 1.0);
        s.setZoom("a.org", 1.25);
        s.setPermission("a.org", 3, 1);
        s.setPermission("b.org", 3, 2);
        s.setAdsAllowed("b.org", true);
        QCOMPARE(s.permission("c.org", 3), 0);
    }
    Sites s(d.filePath("sites.json"));
    QCOMPARE(s.zoom("a.org"), 1.25);
    QCOMPARE(s.permission("a.org", 3), 1);
    QCOMPARE(s.permission("b.org", 3), 2);
    QVERIFY(s.adsAllowed("b.org"));
    QVERIFY(!s.adsAllowed("a.org"));
    s.setZoom("a.org", 1.0);                               // back to the default: nothing left to keep
    QVERIFY(!get(d.filePath("sites.json")).contains("zoom"));
}

void Tests::store_corrupt_file_kept_as_bad()
{
    QTemporaryDir d;
    put(d.filePath("bookmarks.json"), "[[[ broken");
    Bookmarks bm(d.filePath("bookmarks.json"));
    QCOMPARE(bm.all().size(), 0);
    QCOMPARE(get(d.filePath("bookmarks.json")), QByteArray("[[[ broken"));   // reading never writes
    bm.toggle(QUrl("https://a.org/"), "A");
    QCOMPARE(get(d.filePath("bookmarks.json.bad")), QByteArray("[[[ broken"));
    QCOMPARE(Bookmarks(d.filePath("bookmarks.json")).all().size(), 1);
}

void Tests::unique_name_cases()
{
    QTemporaryDir d;
    QCOMPARE(Downloads::uniqueName(d.path(), "a.pdf"), QString("a.pdf"));
    put(d.filePath("a.pdf"), "x");
    QCOMPARE(Downloads::uniqueName(d.path(), "a.pdf"), QString("a (1).pdf"));
    put(d.filePath("a (1).pdf"), "x");
    QCOMPARE(Downloads::uniqueName(d.path(), "a.pdf"), QString("a (2).pdf"));
    put(d.filePath("a.tar.gz"), "x");
    QCOMPARE(Downloads::uniqueName(d.path(), "a.tar.gz"), QString("a (1).tar.gz"));
    QCOMPARE(Downloads::uniqueName(d.path(), "../../etc/passwd"), QString("passwd"));
    QCOMPARE(Downloads::uniqueName(d.path(), ""), QString("download"));
    QCOMPARE(Downloads::uniqueName(d.path(), "/"), QString("download"));
    put(d.filePath(".bashrc"), "x");
    QCOMPARE(Downloads::uniqueName(d.path(), ".bashrc"), QString(".bashrc (1)"));
    put(d.filePath("noext"), "x");
    QCOMPARE(Downloads::uniqueName(d.path(), "noext"), QString("noext (1)"));
    put(d.filePath("v1.2 notes.txt"), "x");
    QCOMPARE(Downloads::uniqueName(d.path(), "v1.2 notes.txt"), QString("v1.2 notes (1).txt"));
}

QTEST_MAIN(Tests)
#include "tst_orca.moc"
