#pragma once
#include <QHash>
#include <QJsonDocument>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>

// Reads and writes the small JSON files orca keeps. A write goes to a temporary file first, so a crash never
// leaves half a file behind.
class JsonFile {
public:
    // ok is false only when the file exists but is not JSON; a missing file is fine and reads as empty.
    static QJsonDocument read(const QString &path, bool *ok);
    static bool write(const QString &path, const QJsonDocument &doc,
                      QJsonDocument::JsonFormat format = QJsonDocument::Compact);
};

// What every store shares: the file, and the one-time copy of a file that would not read, kept as <file>.bad
// before the store writes over it.
class Store {
protected:
    explicit Store(const QString &path) : path(path) {}
    QJsonDocument load();
    void save(const QJsonDocument &doc);
    QString path;

private:
    bool bad = false;
};

struct Bookmark {
    QUrl url;
    QString title;
};

class Bookmarks : public QObject, Store {
    Q_OBJECT
public:
    explicit Bookmarks(const QString &path, QObject *parent = nullptr);
    bool has(const QUrl &url) const;
    void toggle(const QUrl &url, const QString &title);
    void rename(const QUrl &url, const QString &title);
    void remove(const QUrl &url);
    QList<Bookmark> all() const { return list; }
    // Adds Chromium's bookmarks that are not here yet, from its Bookmarks file. Returns how many were added.
    int importChromium(const QString &bookmarksJsonPath);

signals:
    void changed();

private:
    int find(const QUrl &url) const;
    void write();
    QList<Bookmark> list;
};

struct Visit {
    QUrl url;
    QString title;
    int count = 0;
    qint64 last = 0;
};

// The pages visited, for the address bar's suggestions. It keeps the 5000 most recent.
class History : public QObject, Store {
    Q_OBJECT
public:
    explicit History(const QString &path, QObject *parent = nullptr);
    ~History() override;
    void visit(const QUrl &url, const QString &title);
    void retitle(const QUrl &url, const QString &title);
    QList<Visit> suggest(const QString &typed, int n) const;
    QList<Visit> recent(int n) const;      // newest first
    void remove(const QUrl &url);
    void clear();
    int size() const { return visits.size(); }

    static const int CAP = 5000;

private:
    void write();
    QHash<QString, Visit> visits;
    qint64 newest = 0;
    QTimer later;
};

// What orca remembers about each site: its zoom, the answers to its permission requests, whether its ads are
// allowed, and whether to never offer to save its passwords.
class Sites : public QObject, Store {
    Q_OBJECT
public:
    explicit Sites(const QString &path, QObject *parent = nullptr);
    double zoom(const QString &host) const;
    void setZoom(const QString &host, double factor);
    int permission(const QString &host, int feature) const;      // 0 ask, 1 allow, 2 block
    void setPermission(const QString &host, int feature, int answer);
    bool adsAllowed(const QString &host) const;
    void setAdsAllowed(const QString &host, bool allowed);
    bool neverSave(const QString &host) const;
    void setNeverSave(const QString &host, bool never);

private:
    void set(const QString &host, const QString &key, const QJsonValue &value);
    QJsonValue value(const QString &host, const QString &key) const;
    QJsonObject sites() const;
    QJsonDocument doc;
};
