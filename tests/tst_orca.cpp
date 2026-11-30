#include <QtTest>
#include "input.h"
#include "blocklist.h"

static const QString SEARCH = "https://duckduckgo.com/?q=%s";

class Tests : public QObject {
    Q_OBJECT
private slots:
    void resolve_data();
    void resolve();
    void blocklist_parses_hosts();
    void blocklist_blocks_subdomains();
    void blocklist_empty_blocks_nothing();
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

QTEST_MAIN(Tests)
#include "tst_orca.moc"
