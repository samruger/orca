#pragma once
#include "config.h"
#include <QMainWindow>
#include <QElapsedTimer>
#include <QPointer>
#include <QStandardItemModel>
#include <QUrl>
#include <functional>

class Assistant;
class Bookmarks;
class ChatPanel;
class Downloads;
class History;
class Interceptor;
class Page;
class Sites;
class StatusLine;
class Theme;
class Vault;
class QCompleter;
class QDockWidget;
class QFrame;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QProgressBar;
class QToolButton;
class QWebEngineProfile;
class QWebEngineView;
class View;

// What a window needs from the rest of orca. Everything is owned elsewhere and outlives the window.
struct Parts {
    Config config;
    QString configPath;         // where "Set as home page" saves; empty keeps the choice in memory only
    Theme *theme = nullptr;
    Bookmarks *bookmarks = nullptr;
    History *history = nullptr;
    Sites *sites = nullptr;
    Downloads *downloads = nullptr;
    Interceptor *interceptor = nullptr;
    Vault *vault = nullptr;
    QWebEngineProfile *profile = nullptr;
    bool priv = false;
};

// orca's one window: the toolbar, the address bar, and the one page.
class Window : public QMainWindow {
    Q_OBJECT
public:
    explicit Window(const Parts &parts);
    ~Window() override;
    void open(const QUrl &url);
    void setHome(const QUrl &url);
    Page *page() const { return mainPage; }
    // For tests: what the window shows besides the page.
    bool popupShown() const;
    QString barMessage() const;
    QWidget *barWidget() const;
    QLineEdit *addressBar() const { return address; }
    StatusLine *statusLine() const { return status; }
    // The Claude panel; made the first time it opens.
    ChatPanel *chatPanel();
    Assistant *claude() const { return assistant; }
    void showChat(bool on);
    void askClaude(const QString &question);

    // A slim bar under the toolbar with a message and buttons. A new bar replaces the old one.
    struct Choice {
        QString label;
        std::function<void()> act;
        bool primary = false;
    };
    void ask(const QString &text, const QList<Choice> &choices, const QString &icon = "info");
    void hideBar();
    void importChromium();
    void offerSave(const QString &origin, const QString &user, const QString &password);
    void helperReady(const QString &origin);
    void fillOnRequest(const QString &origin);

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void buildChrome();
    void restyle();
    void navigate();
    void suggest(const QString &typed);
    void showUrl();
    void updateButtons();
    void updateSecurity();
    void applyZoom();
    void zoomBy(double step);
    void toggleBookmark();
    void showBookmarksMenu();
    void manageBookmarks();
    void showHistory();
    void showHistoryMenu();
    void showDownloads();
    void showMenu();
    void contextMenu(const QPoint &at);
    void find(bool backwards = false);
    void showFind();
    void closeFind();
    void openPopup(Page *p);
    void closePopup();
    void inspect();
    void print();
    void toggleFullScreen(bool on);
    void setDownloadsBadge();
    void updateDetails();
    void setupPasswords();
    void managePasswords();
    void pickLogin();
    void fillFor(const QUrl &url);
    QString host() const;
    bool escape();

    Parts parts;
    Page *mainPage = nullptr;
    View *view = nullptr;
    QWidget *chrome = nullptr;
    QLineEdit *address = nullptr;
    QCompleter *completer = nullptr;
    QStandardItemModel suggestions;
    QProgressBar *progress = nullptr;
    StatusLine *status = nullptr;
    QElapsedTimer loadClock;
    QToolButton *backBtn = nullptr, *forwardBtn = nullptr, *reloadBtn = nullptr, *homeBtn = nullptr,
                *bookmarksBtn = nullptr, *historyBtn = nullptr, *claudeBtn = nullptr, *downloadsBtn = nullptr, *menuBtn = nullptr;
    QAction *starAct = nullptr, *securityAct = nullptr, *keyAct = nullptr;
    QFrame *bar = nullptr;
    QLabel *barIcon = nullptr, *barText = nullptr;
    QHBoxLayout *barButtons = nullptr;
    QFrame *findBar = nullptr;
    QLineEdit *findEdit = nullptr;
    QLabel *findCount = nullptr;
    QFrame *panel = nullptr;
    QWebEngineView *panelView = nullptr;
    QPointer<Page> panelPage;
    QDockWidget *devDock = nullptr;
    QDockWidget *chatDock = nullptr;
    ChatPanel *chat = nullptr;
    Assistant *assistant = nullptr;
    QWebEngineView *devView = nullptr;
    bool loading = false;
    bool certBad = false;
    bool wasMaximized = false;
};

// What the sign-in script in the page talks to.
class Bridge : public QObject {
    Q_OBJECT
public:
    explicit Bridge(Window *w);
public slots:
    void submitted(const QString &origin, const QString &user, const QString &password);
    void ready(const QString &origin);
    void wantFill(const QString &origin);

private:
    Window *window;
};
