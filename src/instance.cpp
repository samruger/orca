#include "instance.h"
#include <QDataStream>
#include <QLocalSocket>
#include <unistd.h>

bool Instance::forward(const QString &name, const QStringList &args)
{
    QLocalSocket s;
    s.connectToServer(name);
    if (!s.waitForConnected(300))
        return false;
    QByteArray data, framed;
    QDataStream body(&data, QIODevice::WriteOnly);
    body << args;
    QDataStream frame(&framed, QIODevice::WriteOnly);
    frame << data;
    s.write(framed);
    if (!s.waitForBytesWritten(1000))
        return false;
    // Wait for the running one to say it has the arguments, so this process never exits before they arrive.
    return s.waitForReadyRead(2000) && s.readAll() == "ok";
}

bool Instance::listen(const QString &name)
{
    server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!server.listen(name)) {
        // A socket left behind by an orca that crashed: nothing answers on it, so it can go.
        QLocalServer::removeServer(name);
        if (!server.listen(name))
            return false;
    }
    connect(&server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *c = server.nextPendingConnection()) {
            connect(c, &QLocalSocket::disconnected, c, &QObject::deleteLater);
            connect(c, &QLocalSocket::readyRead, c, [this, c] {
                QDataStream in(c);
                in.startTransaction();
                QByteArray data;
                in >> data;
                if (!in.commitTransaction())
                    return;     // not all of it yet
                QStringList args;
                QDataStream body(data);
                body >> args;
                c->write("ok");
                c->flush();
                emit opened(args);
            });
        }
    });
    return true;
}

QString Instance::nameFor(bool priv) { return QString(priv ? "orca-private-%1" : "orca-%1").arg(getuid()); }

QStringList Instance::chromiumFlags()
{
    return {
        // Every page shares one page process instead of one each.
        "--renderer-process-limit=1",
        // Video decoding on the Intel GPU instead of the two CPU cores.
        "--enable-features=VaapiVideoDecoder,VaapiVideoDecodeLinuxGL,AcceleratedVideoDecodeLinuxGL,VaapiIgnoreDriverChecks",
        // Pages you left stay alive in memory for an instant back button: on 3.6 GB that memory matters more.
        "--disable-features=BackForwardCache",
        "--enable-gpu-rasterization",
        "--ignore-gpu-blocklist",
    };
}
