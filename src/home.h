#pragma once
#include <QWebEngineUrlSchemeHandler>
#include <functional>

// Serves orca://home, a page built fresh on every visit from the bookmarks and the theme.
class HomeScheme : public QWebEngineUrlSchemeHandler {
public:
    explicit HomeScheme(std::function<QByteArray()> page, QObject *parent = nullptr)
        : QWebEngineUrlSchemeHandler(parent), page(std::move(page)) {}
    void requestStarted(QWebEngineUrlRequestJob *job) override;
    static void registerScheme();      // before the QApplication exists

private:
    std::function<QByteArray()> page;
};

class Theme;
struct Bookmark;
namespace Home {
QByteArray html(const Theme &theme, const QList<Bookmark> &bookmarks, const QString &searchTemplate);
}
