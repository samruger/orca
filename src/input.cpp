#include "input.h"
#include <QRegularExpression>

namespace Input {

static QUrl search(const QString &text, const QString &tmpl)
{
    QString q = QString::fromUtf8(QUrl::toPercentEncoding(text));
    return QUrl::fromEncoded(QString(tmpl).replace("%s", q).toUtf8());
}

QUrl resolve(const QString &typed, const QString &tmpl)
{
    const QString text = typed.trimmed();
    if (text.isEmpty())
        return QUrl();
    if (text.contains(QRegularExpression("\\s")))
        return search(text, tmpl);
    static const QRegularExpression scheme("^(https?|file|orca|about|chrome|view-source|data|blob):", QRegularExpression::CaseInsensitiveOption);
    if (scheme.match(text).hasMatch())
        return QUrl::fromUserInput(text);
    // The host is everything before the first of / ? # (and a port after it).
    static const QRegularExpression parts("^([^/?#:]+)(:\\d{1,5})?([/?#].*)?$");
    const auto m = parts.match(text);
    if (m.hasMatch()) {
        const QString host = m.captured(1).toLower();
        static const QRegularExpression ip("^\\d{1,3}(\\.\\d{1,3}){3}$");
        static const QRegularExpression named("^([a-z0-9-]+\\.)+[a-z]{2,}$");
        // localhost and raw addresses are nearly always a box at home that speaks plain HTTP.
        if (host == "localhost" || ip.match(host).hasMatch())
            return QUrl("http://" + text);
        if (named.match(host).hasMatch())
            return QUrl("https://" + text);
    }
    return search(text, tmpl);
}

}
