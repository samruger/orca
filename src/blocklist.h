#pragma once
#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QString>
#include <QUrl>
#include <QWebEngineUrlRequestInterceptor>
#include <atomic>
#include <functional>

// Domains that serve ads and trackers, read from a hosts file. A listed domain blocks its subdomains too.
class Blocklist {
public:
    int load(const QString &hostsText);
    bool blocks(const QString &host) const;
    int size() const { return domains.size(); }

private:
    QSet<QString> domains;
};

// Stops requests to listed domains before they leave the machine. It runs on the network thread, so it reads the
// blocklist through a pointer that the updater swaps whole, and never edits one in place.
class Interceptor : public QWebEngineUrlRequestInterceptor {
public:
    Interceptor(std::function<bool(const QString &firstPartyHost)> allowed) : allowed(std::move(allowed)) {}
    void interceptRequest(QWebEngineUrlRequestInfo &info) override;
    void setList(std::shared_ptr<const Blocklist> l) { std::atomic_store(&list, std::move(l)); }
    int blockedCount() const { return blocked.load(); }
    void resetCount() { blocked = 0; }

private:
    std::shared_ptr<const Blocklist> list;
    std::function<bool(const QString &)> allowed;
    std::atomic<int> blocked{0};
};

// Keeps the cached hosts file fresh: loads it at once, fetches a new one when it is missing or a week old.
class BlocklistUpdater : public QObject {
    Q_OBJECT
public:
    BlocklistUpdater(Interceptor *target, QObject *parent = nullptr) : QObject(parent), target(target) {}
    void start(const QString &cachePath, const QUrl &source, int maxAgeDays = 7);

signals:
    void updated(int domains);

private:
    void apply(const QByteArray &text);
    Interceptor *target;
    QNetworkAccessManager net;
};
