#include "identity.h"
#include <QFile>
#include <QLocale>
#include <QRegularExpression>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>

QString Identity::userAgent(const QString &engineUa)
{
    QString ua = engineUa;
    ua.remove(QRegularExpression(" ?QtWebEngine/\\S+"));
    return ua.simplified();
}

QString Identity::acceptLanguage(const QStringList &uiLanguages)
{
    // Each language, then its base language if that is not listed ("en-US" brings "en"), with q falling by 0.1 the
    // way Chrome writes it.
    // Qt lists script forms too ("en-Latn-US", "en-Latn") and Chrome never sends those: a bot wall reads them as
    // a browser that is not Chrome, so the script part is dropped ("en-Latn-US" is "en-US").
    QStringList langs;
    for (QString l : uiLanguages) {
        l.replace('_', '-');
        QStringList parts = l.split('-');
        if (parts.size() > 1 && parts[1].size() == 4)
            parts.removeAt(1);
        l = parts.join('-');
        if (l.isEmpty() || l == "C" || l == "POSIX")
            continue;
        if (!langs.contains(l, Qt::CaseInsensitive))
            langs << l;
        const QString base = l.section('-', 0, 0);
        if (base != l && !langs.contains(base, Qt::CaseInsensitive) && !uiLanguages.contains(base, Qt::CaseInsensitive))
            langs << base;
    }
    if (langs.isEmpty())
        langs = {"en-US", "en"};
    QStringList out;
    for (int i = 0; i < langs.size(); ++i)
        out << (i == 0 ? langs[i] : QString("%1;q=0.%2").arg(langs[i]).arg(qMax(1, 10 - i)));
    return out.join(',');
}

QString Identity::chromeShim()
{
    QFile f(":/orca/chrome.js");
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

void Identity::apply(QWebEngineProfile *profile)
{
    profile->setHttpUserAgent(userAgent(profile->httpUserAgent()));
    profile->setHttpAcceptLanguage(acceptLanguage(QLocale::system().uiLanguages()));
    // In the page's own world, before its scripts run, in every frame: that is where Chrome's window.chrome is.
    QWebEngineScript s;
    s.setName("orca-chrome");
    s.setSourceCode(chromeShim());
    s.setInjectionPoint(QWebEngineScript::DocumentCreation);
    s.setWorldId(QWebEngineScript::MainWorld);
    s.setRunsOnSubFrames(true);
    profile->scripts()->insert(s);
}
