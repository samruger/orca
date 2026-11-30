#include "notify.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QVariantMap>

namespace Notify {
void send(const QString &title, const QString &body, const QString &icon)
{
    QDBusMessage m = QDBusMessage::createMethodCall("org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                                                    "org.freedesktop.Notifications", "Notify");
    m << QString("orca") << uint(0) << icon << title << body << QStringList() << QVariantMap() << int(5000);
    QDBusConnection::sessionBus().call(m, QDBus::NoBlock);
}
}
