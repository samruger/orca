#include "downloads.h"
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

// The extension to keep when numbering a name: up to two short parts (".pdf", ".tar.gz"), never the whole name.
static qsizetype extensionAt(const QString &name)
{
    static const QRegularExpression part("^[A-Za-z0-9]{1,5}$");
    qsizetype at = name.size();
    for (int parts = 0; parts < 2; ++parts) {
        const qsizetype dot = name.lastIndexOf(u'.', at - 1);
        if (dot <= 0 || !part.match(name.mid(dot + 1, at - dot - 1)).hasMatch())
            break;
        at = dot;
    }
    return at;
}

QString Downloads::uniqueName(const QString &dir, const QString &suggested)
{
    QString name = QFileInfo(QString(suggested).replace(u'\\', u'/')).fileName().trimmed();
    if (name.isEmpty() || name == "." || name == "..")
        name = "download";
    const QDir d(dir);
    if (!d.exists(name))
        return name;
    const qsizetype at = extensionAt(name);
    const QString base = name.left(at), ext = name.mid(at);
    for (int i = 1;; ++i) {
        const QString n = QString("%1 (%2)%3").arg(base).arg(i).arg(ext);
        if (!d.exists(n))
            return n;
    }
}

void Downloads::take(QWebEngineDownloadRequest *d)
{
    QDir().mkpath(dir);
    d->setDownloadDirectory(dir);
    d->setDownloadFileName(uniqueName(dir, d->downloadFileName()));
    list.prepend(d);
    connect(d, &QWebEngineDownloadRequest::receivedBytesChanged, this, &Downloads::changed);
    connect(d, &QWebEngineDownloadRequest::stateChanged, this, [this, d](QWebEngineDownloadRequest::DownloadState s) {
        if (s == QWebEngineDownloadRequest::DownloadCompleted || s == QWebEngineDownloadRequest::DownloadInterrupted)
            emit finished(QDir(d->downloadDirectory()).filePath(d->downloadFileName()),
                          s == QWebEngineDownloadRequest::DownloadCompleted);
        emit changed();
    });
    d->accept();
    emit changed();
}

QList<QWebEngineDownloadRequest *> Downloads::items() const
{
    QList<QWebEngineDownloadRequest *> out;
    for (const auto &p : list)
        if (p)
            out.append(p);
    return out;
}

int Downloads::active() const
{
    int n = 0;
    for (auto *d : items())
        n += d->state() == QWebEngineDownloadRequest::DownloadInProgress;
    return n;
}

void Downloads::forget(QWebEngineDownloadRequest *d)
{
    list.removeIf([d](const QPointer<QWebEngineDownloadRequest> &p) { return !p || p == d; });
    emit changed();
}
