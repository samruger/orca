#include <QApplication>
#include <QWebEngineView>
#include "input.h"

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("orca");
    app.setDesktopFileName("orca");
    QWebEngineView view;
    const QStringList args = app.arguments().mid(1);
    view.load(args.isEmpty() ? QUrl("about:blank") : Input::resolve(args.first(), "https://duckduckgo.com/?q=%s"));
    view.resize(1100, 800);
    view.show();
    return app.exec();
}
