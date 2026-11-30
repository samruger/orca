#pragma once
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QWebEngineDownloadRequest>

// Every download goes straight to one folder, under a name no other file there has. Nothing asks where.
class Downloads : public QObject {
    Q_OBJECT
public:
    explicit Downloads(const QString &dir, QObject *parent = nullptr) : QObject(parent), dir(dir) {}
    static QString uniqueName(const QString &dir, const QString &suggested);
    void take(QWebEngineDownloadRequest *d);
    QList<QWebEngineDownloadRequest *> items() const;
    int active() const;
    QString folder() const { return dir; }
    void forget(QWebEngineDownloadRequest *d);

signals:
    void changed();
    void finished(const QString &path, bool ok);

private:
    QString dir;
    QList<QPointer<QWebEngineDownloadRequest>> list;
};
