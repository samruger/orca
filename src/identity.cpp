#include "identity.h"
#include <QLocale>
#include <QWebEngineClientHints>
#include <QWebEngineProfile>
#include <QtWebEngineCore/qtwebenginecoreglobal.h>

#ifndef ORCA_VERSION
#define ORCA_VERSION "0"
#endif

QString Identity::userAgent(const QString &engineUa, const QString &orcaVersion)
{
    return (engineUa.simplified() + " orca/" + orcaVersion).trimmed();
}

QString Identity::acceptLanguage(const QStringList &uiLanguages)
{
    // Each language, then its base language if that is not listed ("en-US" brings "en"), with q falling by 0.1 the
    // way Chromium writes it. Qt also lists script forms ("en-Latn-US", "en-Latn"); browsers send a language and
    // region only, so the script part is dropped.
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

// Chromium's rule (embedder_support/user_agent_utils.cc): the brand's two odd characters and its version are
// picked by the major version.
QString Identity::greaseBrand(int major)
{
    static const char chars[] = {' ', '(', ':', '-', '.', '/', ')', ';', '=', '?', '_'};
    return QString("Not%1A%2Brand").arg(QChar(chars[major % 11])).arg(QChar(chars[(major + 1) % 11]));
}

QString Identity::greaseVersion(int major)
{
    static const char *versions[] = {"8", "99", "24"};
    return versions[major % 3];
}

QVariantMap Identity::brands(const QString &orcaVersion, const QString &chromiumVersion)
{
    const int major = chromiumVersion.section('.', 0, 0).toInt();
    return {{"orca", orcaVersion},
            {"Chromium", chromiumVersion},
            {greaseBrand(major), greaseVersion(major) + ".0.0.0"}};
}

void Identity::apply(QWebEngineProfile *profile)
{
    const QString orca = ORCA_VERSION;
    profile->setHttpUserAgent(userAgent(profile->httpUserAgent(), orca));
    profile->setHttpAcceptLanguage(acceptLanguage(QLocale::system().uiLanguages()));
    // Setting the list replaces Qt's, so the real Chromium and the made-up brand go in with orca's.
    profile->clientHints()->setFullVersionList(brands(orca, qWebEngineChromiumVersion()));
}
