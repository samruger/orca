#include <QtTest>
#include "input.h"

static const QString SEARCH = "https://duckduckgo.com/?q=%s";

class Tests : public QObject {
    Q_OBJECT
private slots:
    void resolve_data();
    void resolve();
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

QTEST_MAIN(Tests)
#include "tst_orca.moc"
