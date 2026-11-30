#pragma once
#include <QLocalServer>
#include <QObject>
#include <QStringList>

// One orca at a time. A second launch hands its arguments to the running one and exits, so opening a link from
// another app loads it in the window that is already there instead of starting another browser.
class Instance : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    static bool forward(const QString &name, const QStringList &args);
    bool listen(const QString &name);
    static QString nameFor(bool priv);
    // The engine's flags: the lighter path on a two-core laptop.
    static QStringList chromiumFlags();

signals:
    void opened(const QStringList &args);

private:
    QLocalServer server;
};
