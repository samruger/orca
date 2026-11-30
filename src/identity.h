#pragma once
#include <QString>
#include <QStringList>

class QWebEngineProfile;

// How orca presents itself to sites: as the Chromium it is underneath, the way Chrome does it. Out of the box Qt
// WebEngine names itself "QtWebEngine" in the user agent, sends no Accept-Language, and has an empty window.chrome.
// Bot walls such as eBay's (Akamai) treat those as signs of a bot.
namespace Identity {
// The engine's user agent without its "QtWebEngine/x.y.z" token.
QString userAgent(const QString &engineUa);
// An Accept-Language value like Chrome's, from the system's languages: "en-US,en;q=0.9".
QString acceptLanguage(const QStringList &uiLanguages);
// The script that fills window.chrome in like Chrome's (app, csi, loadTimes).
QString chromeShim();
// All three, on a profile.
void apply(QWebEngineProfile *profile);
}
