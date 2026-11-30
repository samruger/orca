#pragma once
#include <QString>
#include <QStringList>
#include <QVariantMap>

class QWebEngineProfile;

// How orca names itself to sites: truthfully, as orca on Qt WebEngine's Chromium, the way Edge or Brave name
// themselves on theirs. Nothing here claims to be another browser or another version.
namespace Identity {
// Qt WebEngine's own user agent, which already names Qt WebEngine and its Chromium, with "orca/x.y.z" added at
// the end the way other Chromium browsers add theirs ("Edg/…", "OPR/…").
QString userAgent(const QString &engineUa, const QString &orcaVersion);
// The user's languages for Accept-Language, as Chromium browsers write them: "en-US,en;q=0.9". Qt WebEngine sends
// none at all, which no ordinary browser does.
QString acceptLanguage(const QStringList &uiLanguages);
// The brands in Sec-CH-UA and navigator.userAgentData: orca, the real Chromium underneath, and the made-up brand
// every Chromium adds so that sites do not match on the exact list.
QVariantMap brands(const QString &orcaVersion, const QString &chromiumVersion);
// The made-up brand, by Chromium's own rule from its major version: 140 gives "Not=A?Brand" version "24".
QString greaseBrand(int major);
QString greaseVersion(int major);
// All of it, on a profile.
void apply(QWebEngineProfile *profile);
}
