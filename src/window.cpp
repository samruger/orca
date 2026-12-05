#include "window.h"
#include "assistant.h"
#include "blocklist.h"
#include "chat.h"
#include "chromium.h"
#include "downloads.h"
#include "icons.h"
#include "input.h"
#include "notify.h"
#include "page.h"
#include "status.h"
#include "store.h"
#include "theme.h"
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCompleter>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPrintDialog>
#include <QPrinter>
#include <QProgressBar>
#include <QPushButton>
#include <QShortcut>
#include <QStandardItem>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWebEngineCertificateError>
#include <QWebEngineContextMenuRequest>
#include <QWebEngineFindTextResult>
#include <QWebEngineFullScreenRequest>
#include <QWebEngineHistory>
#include <QWebEngineLoadingInfo>
#include <QWebEnginePermission>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineSettings>
#include <QWebEngineView>

// The page's view. It hands the right-click menu and the mouse's back and forward buttons to the window.
class View : public QWebEngineView {
public:
    using QWebEngineView::QWebEngineView;
    std::function<void(const QPoint &)> onMenu;

protected:
    void contextMenuEvent(QContextMenuEvent *e) override
    {
        if (onMenu)
            onMenu(e->globalPos());
    }
};

static QString permissionName(QWebEnginePermission::PermissionType t)
{
    switch (t) {
    case QWebEnginePermission::PermissionType::MediaAudioCapture: return "your microphone";
    case QWebEnginePermission::PermissionType::MediaVideoCapture: return "your camera";
    case QWebEnginePermission::PermissionType::MediaAudioVideoCapture: return "your camera and microphone";
    case QWebEnginePermission::PermissionType::DesktopVideoCapture: return "your screen";
    case QWebEnginePermission::PermissionType::DesktopAudioVideoCapture: return "your screen and its sound";
    case QWebEnginePermission::PermissionType::MouseLock: return "the mouse pointer";
    case QWebEnginePermission::PermissionType::Notifications: return "notifications";
    case QWebEnginePermission::PermissionType::Geolocation: return "your location";
    case QWebEnginePermission::PermissionType::ClipboardReadWrite: return "the clipboard";
    case QWebEnginePermission::PermissionType::LocalFontsAccess: return "your fonts";
    default: return "a feature of this computer";
    }
}

Window::Window(const Parts &p) : parts(p)
{
    setWindowTitle(parts.priv ? "orca (private)" : "orca");
    resize(1200, 860);

    mainPage = new Page(parts.profile, this);
    view = new View(this);
    view->setPage(mainPage);
    view->onMenu = [this](const QPoint &at) { contextMenu(at); };

    auto *s = mainPage->settings();
    s->setAttribute(QWebEngineSettings::FullScreenSupportEnabled, true);
    s->setAttribute(QWebEngineSettings::PluginsEnabled, true);           // the built-in PDF viewer
    s->setAttribute(QWebEngineSettings::PdfViewerEnabled, true);
    s->setAttribute(QWebEngineSettings::ScrollAnimatorEnabled, false);   // smooth scrolling costs frames on two slow cores
    s->setAttribute(QWebEngineSettings::DnsPrefetchEnabled, true);
    s->setAttribute(QWebEngineSettings::ScreenCaptureEnabled, true);
    s->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, true);

    assistant = new Assistant(this);
    assistant->setProgram(Assistant::findClaude(parts.config.claude));
    assistant->setModel(parts.config.claudeModel, parts.config.claudeEffort);
    assistant->setWorkDir(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/claude");

    buildChrome();

    connect(mainPage, &Page::wantsUrl, this, &Window::open);
    connect(mainPage, &Page::popup, this, &Window::openPopup);
    connect(mainPage, &QWebEnginePage::urlChanged, this, [this] {
        showUrl();
        updateButtons();
        applyZoom();
    });
    connect(mainPage, &QWebEnginePage::titleChanged, this, [this](const QString &t) {
        setWindowTitle((t.isEmpty() ? QString("orca") : t + " — orca") + (parts.priv ? " (private)" : ""));
        if (!parts.priv)
            parts.history->retitle(mainPage->url(), t);
    });
    connect(mainPage, &QWebEnginePage::loadStarted, this, [this] {
        loading = true;
        certBad = false;
        progress->setValue(5);
        progress->show();
        if (parts.interceptor)
            parts.interceptor->resetCount();
        updateButtons();
        updateSecurity();
    });
    connect(mainPage, &QWebEnginePage::loadProgress, this, [this](int v) {
        progress->setValue(std::max(5, v));
        if (loading && v < 100)     // 100 can arrive after "Done"; it adds nothing
            status->setMessage(QString("Loading %1… %2%").arg(host().isEmpty() ? QString("page") : host()).arg(v));
    });
    connect(mainPage, &QWebEnginePage::loadingChanged, this, [this](const QWebEngineLoadingInfo &info) {
        const QString where = info.url().host().isEmpty() ? QString("page") : info.url().host();
        switch (info.status()) {
        case QWebEngineLoadingInfo::LoadStartedStatus:
            loadClock.start();
            status->setMessage("Loading " + where + "…");
            break;
        case QWebEngineLoadingInfo::LoadSucceededStatus:
            status->setMessage(loadClock.isValid() ? QString("Done in %1 s").arg(loadClock.elapsed() / 1000.0, 0, 'f', 1)
                                                   : QString("Done"));
            break;
        case QWebEngineLoadingInfo::LoadStoppedStatus:
            status->setMessage("Stopped");
            break;
        case QWebEngineLoadingInfo::LoadFailedStatus:
            status->setMessage("Couldn't load " + where + (info.errorString().isEmpty() ? QString() : ": " + info.errorString()));
            break;
        }
        updateDetails();
    });
    connect(mainPage, &QWebEnginePage::linkHovered, this, [this](const QUrl &url) { status->setLink(url); });
    connect(mainPage, &QWebEnginePage::loadFinished, this, [this](bool ok) {
        loading = false;
        progress->hide();
        updateButtons();
        updateSecurity();
        if (ok && !parts.priv)
            parts.history->visit(mainPage->url(), mainPage->title());
        if (ok)
            fillFor(mainPage->url());
    });
    connect(mainPage, &QWebEnginePage::iconChanged, this, [this] { updateSecurity(); });

    connect(mainPage, &QWebEnginePage::certificateError, this, [this](QWebEngineCertificateError err) {
        err.defer();
        certBad = true;
        updateSecurity();
        auto e = std::make_shared<QWebEngineCertificateError>(err);
        ask("Not secure: " + err.description(),
            {{"Go back", [this, e] { e->rejectCertificate(); hideBar(); if (mainPage->history()->canGoBack()) mainPage->triggerAction(QWebEnginePage::Back); }, true},
             {"Proceed once", [this, e] { e->acceptCertificate(); hideBar(); }}},
            "warning");
    });

    connect(mainPage, &QWebEnginePage::permissionRequested, this, [this](QWebEnginePermission perm) {
        // Qt keeps each answer for the site itself, so a request only reaches here when there is none yet.
        const QString who = perm.origin().host().isEmpty() ? QString("This page") : perm.origin().host();
        auto pr = std::make_shared<QWebEnginePermission>(perm);
        ask(who + " wants to use " + permissionName(perm.permissionType()),
            {{"Allow", [this, pr] { pr->grant(); hideBar(); }, true}, {"Block", [this, pr] { pr->deny(); hideBar(); }}});
    });

    connect(mainPage, &QWebEnginePage::fullScreenRequested, this, [this](QWebEngineFullScreenRequest r) {
        r.accept();
        toggleFullScreen(r.toggleOn());
    });

    connect(mainPage, &QWebEnginePage::windowCloseRequested, this, [this] { open(QUrl(parts.config.home)); });
    connect(view, &QWebEngineView::printRequested, this, &Window::print);
    connect(mainPage, &QWebEnginePage::findTextFinished, this, [this](const QWebEngineFindTextResult &r) {
        findCount->setText(r.numberOfMatches() ? QString("%1 of %2").arg(r.activeMatch()).arg(r.numberOfMatches())
                                               : findEdit->text().isEmpty() ? QString() : QString("none"));
    });

    connect(parts.downloads, &Downloads::changed, this, &Window::setDownloadsBadge);
    connect(parts.downloads, &Downloads::changed, this, &Window::updateDetails);
    // Ads keep being blocked after the page has loaded, and nothing signals it: look once a second.
    auto *tick = new QTimer(this);
    connect(tick, &QTimer::timeout, this, &Window::updateDetails);
    tick->start(1000);
    connect(parts.theme, &Theme::changed, this, [this] {
        restyle();
        if (mainPage->url() == QUrl(parts.config.home) || mainPage->url().scheme() == "orca")
            mainPage->triggerAction(QWebEnginePage::Reload);
    });
    connect(parts.bookmarks, &Bookmarks::changed, this, &Window::showUrl);

    // The mouse's side buttons go back and forward. Chromium would ignore them here, so orca takes them first.
    qApp->installEventFilter(this);

    setupPasswords();
    restyle();
}

Window::~Window() { qApp->removeEventFilter(this); }

QString Window::host() const { return mainPage->url().host(); }

bool Window::popupShown() const { return panel && panel->isVisible(); }
QString Window::barMessage() const { return bar && bar->isVisible() ? barText->text() : QString(); }
QWidget *Window::barWidget() const { return bar; }

// ------------------------------------------------------------------ chrome

void Window::buildChrome()
{
    auto *central = new QWidget(this);
    central->setObjectName("chrome");
    auto *col = new QVBoxLayout(central);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(0);

    chrome = new QWidget(central);
    auto *row = new QHBoxLayout(chrome);
    row->setContentsMargins(6, 5, 6, 5);
    row->setSpacing(2);
    auto button = [&](const QString &tip, std::function<void()> act) {
        auto *b = new QToolButton(chrome);
        b->setToolTip(tip);
        b->setIconSize(QSize(18, 18));
        b->setAutoRaise(true);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QToolButton::clicked, this, act);
        row->addWidget(b);
        return b;
    };
    backBtn = button("Back (Alt+Left)", [this] { mainPage->triggerAction(QWebEnginePage::Back); });
    forwardBtn = button("Forward (Alt+Right)", [this] { mainPage->triggerAction(QWebEnginePage::Forward); });
    reloadBtn = button("Reload (Ctrl+R)", [this] {
        mainPage->triggerAction(loading ? QWebEnginePage::Stop : QWebEnginePage::Reload);
    });
    homeBtn = button("Home (Alt+Home)", [this] { open(QUrl(parts.config.home)); });

    address = new QLineEdit(chrome);
    address->setPlaceholderText("Search or type an address");
    address->setClearButtonEnabled(false);
    address->installEventFilter(this);
    securityAct = address->addAction(QIcon(), QLineEdit::LeadingPosition);
    keyAct = address->addAction(QIcon(), QLineEdit::TrailingPosition);
    keyAct->setToolTip("Saved logins for this site");
    keyAct->setVisible(false);
    connect(keyAct, &QAction::triggered, this, &Window::pickLogin);
    starAct = address->addAction(QIcon(), QLineEdit::TrailingPosition);
    starAct->setToolTip("Bookmark this page (Ctrl+D)");
    connect(starAct, &QAction::triggered, this, &Window::toggleBookmark);
    connect(address, &QLineEdit::returnPressed, this, &Window::navigate);
    connect(address, &QLineEdit::textEdited, this, &Window::suggest);
    row->addWidget(address, 1);

    completer = new QCompleter(&suggestions, this);
    completer->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
    completer->setMaxVisibleItems(8);
    completer->setWidget(address);
    connect(completer, qOverload<const QModelIndex &>(&QCompleter::activated), this, [this](const QModelIndex &i) {
        const QUrl url = i.data(Qt::UserRole).toUrl();
        QTimer::singleShot(0, this, [this, url] { open(url); view->setFocus(); });
    });

    bookmarksBtn = button("Bookmarks (Ctrl+B)", [this] { showBookmarksMenu(); });
    historyBtn = button("Recent history (Ctrl+H for all)", [this] { showHistoryMenu(); });
    claudeBtn = button("Ask Claude about this page (Ctrl+Shift+A)", [this] { showChat(!(chatDock && chatDock->isVisible())); });
    claudeBtn->setCheckable(true);
    claudeBtn->setVisible(!parts.priv);        // a private window sends nothing anywhere
    downloadsBtn = button("Downloads (Ctrl+J)", [this] { showDownloads(); });
    menuBtn = button("Menu", [this] { showMenu(); });
    col->addWidget(chrome);

    progress = new QProgressBar(central);
    progress->setTextVisible(false);
    progress->setFixedHeight(2);
    progress->setRange(0, 100);
    progress->hide();
    col->addWidget(progress);

    bar = new QFrame(central);
    bar->setObjectName("bar");
    auto *brow = new QHBoxLayout(bar);
    brow->setContentsMargins(12, 6, 8, 6);
    barIcon = new QLabel(bar);
    barText = new QLabel(bar);
    barText->setWordWrap(true);
    barButtons = new QHBoxLayout();
    brow->addWidget(barIcon);
    brow->addWidget(barText, 1);
    brow->addLayout(barButtons);
    bar->hide();
    col->addWidget(bar);

    // The page and, over it when a sign-in asks for one, the popup panel.
    auto *stage = new QWidget(central);
    auto *stageLay = new QVBoxLayout(stage);
    stageLay->setContentsMargins(0, 0, 0, 0);
    stageLay->addWidget(view);
    col->addWidget(stage, 1);

    panel = new QFrame(stage);
    panel->setObjectName("bar");
    panel->setFrameShape(QFrame::StyledPanel);
    auto *plo = new QVBoxLayout(panel);
    plo->setContentsMargins(1, 1, 1, 1);
    plo->setSpacing(0);
    auto *phead = new QHBoxLayout();
    phead->setContentsMargins(10, 4, 4, 4);
    auto *ptitle = new QLabel("Sign-in window", panel);
    auto *pclose = new QToolButton(panel);
    pclose->setObjectName("panelClose");
    pclose->setAutoRaise(true);
    connect(pclose, &QToolButton::clicked, this, &Window::closePopup);
    phead->addWidget(ptitle, 1);
    phead->addWidget(pclose);
    plo->addLayout(phead);
    panelView = new QWebEngineView(panel);
    plo->addWidget(panelView, 1);
    panel->hide();
    stage->installEventFilter(this);

    findBar = new QFrame(central);
    findBar->setObjectName("bar");
    auto *frow = new QHBoxLayout(findBar);
    frow->setContentsMargins(8, 4, 8, 4);
    findEdit = new QLineEdit(findBar);
    findEdit->setPlaceholderText("Find in page");
    findEdit->setMaximumWidth(320);
    findCount = new QLabel(findBar);
    auto *fup = new QToolButton(findBar);
    fup->setObjectName("findUp");
    auto *fdown = new QToolButton(findBar);
    fdown->setObjectName("findDown");
    auto *fclose = new QToolButton(findBar);
    fclose->setObjectName("findClose");
    for (auto *b : {fup, fdown, fclose})
        b->setAutoRaise(true);
    connect(findEdit, &QLineEdit::textChanged, this, [this] { find(); });
    connect(findEdit, &QLineEdit::returnPressed, this, [this] { find(QApplication::keyboardModifiers() & Qt::ShiftModifier); });
    connect(fup, &QToolButton::clicked, this, [this] { find(true); });
    connect(fdown, &QToolButton::clicked, this, [this] { find(false); });
    connect(fclose, &QToolButton::clicked, this, &Window::closeFind);
    findEdit->installEventFilter(this);
    frow->addWidget(findEdit);
    frow->addWidget(fup);
    frow->addWidget(fdown);
    frow->addWidget(findCount);
    frow->addStretch(1);
    frow->addWidget(fclose);
    findBar->hide();
    col->addWidget(findBar);

    setCentralWidget(central);
    status = new StatusLine(this);
    setStatusBar(status);

    auto key = [this](const QKeySequence &k, std::function<void()> act) {
        auto *s = new QShortcut(k, this);
        s->setContext(Qt::WindowShortcut);
        connect(s, &QShortcut::activated, this, act);
    };
    key(QKeySequence("Ctrl+L"), [this] { address->setFocus(); address->selectAll(); });
    key(QKeySequence("F6"), [this] { address->setFocus(); address->selectAll(); });
    key(QKeySequence("Ctrl+R"), [this] { mainPage->triggerAction(QWebEnginePage::Reload); });
    key(QKeySequence("F5"), [this] { mainPage->triggerAction(QWebEnginePage::Reload); });
    key(QKeySequence("Ctrl+Shift+R"), [this] { mainPage->triggerAction(QWebEnginePage::ReloadAndBypassCache); });
    key(QKeySequence("Alt+Left"), [this] { mainPage->triggerAction(QWebEnginePage::Back); });
    key(QKeySequence("Alt+Right"), [this] { mainPage->triggerAction(QWebEnginePage::Forward); });
    key(QKeySequence("Alt+Home"), [this] { open(QUrl(parts.config.home)); });
    key(QKeySequence("Ctrl+D"), [this] { toggleBookmark(); });
    key(QKeySequence("Ctrl+B"), [this] { showBookmarksMenu(); });
    key(QKeySequence("Ctrl+J"), [this] { showDownloads(); });
    key(QKeySequence("Ctrl+H"), [this] { showHistory(); });
    key(QKeySequence("Ctrl+Shift+A"), [this] {
        if (!parts.priv)
            showChat(!(chatDock && chatDock->isVisible()));
    });
    key(QKeySequence("Ctrl+F"), [this] { showFind(); });
    key(QKeySequence("Ctrl+G"), [this] { find(false); });
    key(QKeySequence("Ctrl+Shift+G"), [this] { find(true); });
    key(QKeySequence("Ctrl+="), [this] { zoomBy(0.1); });
    key(QKeySequence("Ctrl++"), [this] { zoomBy(0.1); });
    key(QKeySequence("Ctrl+-"), [this] { zoomBy(-0.1); });
    key(QKeySequence("Ctrl+0"), [this] { zoomBy(0); });
    key(QKeySequence("F11"), [this] { toggleFullScreen(!isFullScreen()); });
    key(QKeySequence("F12"), [this] { inspect(); });
    key(QKeySequence("Ctrl+Shift+I"), [this] { inspect(); });
    key(QKeySequence("Ctrl+P"), [this] { print(); });
    key(QKeySequence("Ctrl+S"), [this] { mainPage->triggerAction(QWebEnginePage::SavePage); });
    key(QKeySequence("Ctrl+U"), [this] { open(QUrl("view-source:" + mainPage->url().toString())); });
    key(QKeySequence("Ctrl+Q"), [this] { close(); });
    key(QKeySequence("Ctrl+W"), [this] { close(); });
}

void Window::restyle()
{
    const Theme &t = *parts.theme;
    qApp->setPalette(t.palette());
    qApp->setStyleSheet(t.styleSheet());
    backBtn->setIcon(Icons::get("back", t.fg));
    forwardBtn->setIcon(Icons::get("forward", t.fg));
    homeBtn->setIcon(Icons::get("home", t.fg));
    bookmarksBtn->setIcon(Icons::get("bookmarks", t.fg));
    historyBtn->setIcon(Icons::get("history", t.fg));
    claudeBtn->setIcon(Icons::get("claude", t.accent));
    menuBtn->setIcon(Icons::get("menu", t.fg));
    keyAct->setIcon(Icons::get("key", t.accent));
    for (auto *b : findChildren<QToolButton *>()) {
        if (b->objectName() == "findUp")
            b->setIcon(Icons::get("up", t.fg));
        else if (b->objectName() == "findDown")
            b->setIcon(Icons::get("down", t.fg));
        else if (b->objectName() == "findClose" || b->objectName() == "panelClose")
            b->setIcon(Icons::get("close", t.fg));
    }
    // Pages that ask whether the desktop is dark get the theme's answer.
    qApp->styleHints()->setColorScheme(t.dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    setDownloadsBadge();
    updateButtons();
    updateSecurity();
    showUrl();
}

void Window::updateButtons()
{
    const Theme &t = *parts.theme;
    backBtn->setEnabled(mainPage->history()->canGoBack());
    forwardBtn->setEnabled(mainPage->history()->canGoForward());
    backBtn->setIcon(Icons::get("back", backBtn->isEnabled() ? t.fg : t.muted));
    forwardBtn->setIcon(Icons::get("forward", forwardBtn->isEnabled() ? t.fg : t.muted));
    reloadBtn->setIcon(Icons::get(loading ? "stop" : "reload", t.fg));
    reloadBtn->setToolTip(loading ? "Stop (Esc)" : "Reload (Ctrl+R)");
}

void Window::updateSecurity()
{
    const Theme &t = *parts.theme;
    const QString scheme = mainPage->url().scheme();
    if (certBad) {
        securityAct->setIcon(Icons::get("warning", t.red));
        securityAct->setToolTip("Not secure: the site's certificate is not valid");
    } else if (scheme == "https") {
        securityAct->setIcon(Icons::get("lock", t.muted));
        securityAct->setToolTip("Secure connection");
    } else if (scheme == "http") {
        securityAct->setIcon(Icons::get("warning", t.yellow));
        securityAct->setToolTip("Not secure: this page is not encrypted");
    } else {
        securityAct->setIcon(Icons::get("info", t.muted));
        securityAct->setToolTip(QString());
    }
}

void Window::showUrl()
{
    const QUrl url = mainPage->url();
    if (!address->hasFocus())
        address->setText(url.scheme() == "orca" || url.isEmpty() || url == QUrl("about:blank") ? QString() : url.toString());
    const bool on = parts.bookmarks->has(url);
    starAct->setIcon(Icons::get(on ? "star-on" : "star", on ? parts.theme->yellow : parts.theme->fg));
    starAct->setToolTip(on ? "Remove bookmark (Ctrl+D)" : "Bookmark this page (Ctrl+D)");
    starAct->setVisible(url.scheme() != "orca" && !url.isEmpty());
}

void Window::setDownloadsBadge()
{
    downloadsBtn->setIcon(Icons::get("download", parts.theme->fg, parts.downloads->active() ? parts.theme->accent : QColor()));
}

void Window::updateDetails()
{
    QStringList bits;
    if (const int n = parts.interceptor ? parts.interceptor->blockedCount() : 0)
        bits << QString("%1 blocked").arg(n);
    if (const int z = qRound(mainPage->zoomFactor() * 100); z != 100)
        bits << QString("%1%").arg(z);
    if (const int n = parts.downloads->active())
        bits << (n == 1 ? QString("1 download") : QString("%1 downloads").arg(n));
    if (parts.priv)
        bits << "Private";
    status->setDetails(bits.join("  ·  "));
}

// ------------------------------------------------------------------ navigating

void Window::open(const QUrl &url)
{
    if (!url.isValid())
        return;
    hideBar();
    view->setFocus();
    mainPage->load(url);
}

void Window::setHome(const QUrl &url)
{
    parts.config.home = url.toString();
    const bool saved = parts.configPath.isEmpty() || Config::saveHome(parts.configPath, parts.config.home);
    const QString shown = url.scheme() == "orca" ? QString("orca's start page") : url.toDisplayString();
    status->setMessage(saved ? "Home page is now " + shown : "Couldn't save the home page to " + parts.configPath);
}

void Window::navigate()
{
    if (completer->popup()->isVisible() && completer->popup()->currentIndex().isValid())
        return;     // the completer's own activation handles it
    const QUrl url = Input::resolve(address->text(), parts.config.search);
    completer->popup()->hide();
    if (url.isValid())
        open(url);
}

void Window::suggest(const QString &typed)
{
    suggestions.clear();
    if (typed.trimmed().isEmpty()) {
        completer->popup()->hide();
        return;
    }
    QList<QUrl> seen;
    auto add = [&](const QUrl &url, const QString &title, bool mark) {
        if (seen.contains(url) || seen.size() >= 8)
            return;
        seen << url;
        QString shown = url.toString(QUrl::RemoveScheme).mid(2);
        if (shown.startsWith("www."))
            shown = shown.mid(4);
        if (shown.endsWith('/'))
            shown.chop(1);
        auto *item = new QStandardItem((mark ? "★ " : "") + shown + (title.isEmpty() ? QString() : "   —   " + title));
        item->setData(url, Qt::UserRole);
        suggestions.appendRow(item);
    };
    const QString t = typed.trimmed().toLower();
    for (const auto &b : parts.bookmarks->all())
        if (b.url.toString().toLower().contains(t) || b.title.toLower().contains(t))
            add(b.url, b.title, true);
    for (const auto &v : parts.history->suggest(typed, 8))
        add(v.url, v.title, false);
    if (suggestions.rowCount()) {
        completer->complete(address->rect().adjusted(0, 4, 0, 4));
        completer->popup()->setCurrentIndex(QModelIndex());
    } else {
        completer->popup()->hide();
    }
}

void Window::applyZoom()
{
    const double z = parts.sites->zoom(host());
    if (!qFuzzyCompare(mainPage->zoomFactor(), z))
        mainPage->setZoomFactor(z);
    updateDetails();
}

void Window::zoomBy(double step)
{
    const double z = step == 0 ? 1.0 : std::clamp(std::round((mainPage->zoomFactor() + step) * 10) / 10, 0.3, 3.0);
    mainPage->setZoomFactor(z);
    parts.sites->setZoom(host(), z);
    updateDetails();
}

// ------------------------------------------------------------------ the bar

void Window::ask(const QString &text, const QList<Choice> &choices, const QString &icon)
{
    while (auto *item = barButtons->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    const Theme &t = *parts.theme;
    barIcon->setPixmap(Icons::get(icon, icon == "warning" ? t.yellow : t.accent).pixmap(18, 18));
    barText->setText(text);
    for (const auto &c : choices) {
        auto *b = new QPushButton(c.label, bar);
        if (c.primary)
            b->setObjectName("primary");
        b->setFocusPolicy(Qt::NoFocus);
        auto act = c.act;
        connect(b, &QPushButton::clicked, this, [act] { act(); });
        barButtons->addWidget(b);
    }
    auto *x = new QToolButton(bar);
    x->setIcon(Icons::get("close", t.fg));
    x->setAutoRaise(true);
    x->setFocusPolicy(Qt::NoFocus);     // like the answers: the bar is answered with the mouse, never by a stray key
    connect(x, &QToolButton::clicked, this, &Window::hideBar);
    barButtons->addWidget(x);
    bar->show();
}

void Window::hideBar() { bar->hide(); }

// ------------------------------------------------------------------ bookmarks

void Window::toggleBookmark()
{
    const QUrl url = mainPage->url();
    if (url.isEmpty() || url.scheme() == "orca")
        return;
    parts.bookmarks->toggle(url, mainPage->title());
}

void Window::showBookmarksMenu()
{
    QMenu m(this);
    const auto all = parts.bookmarks->all();
    for (const auto &b : all) {
        const QString name = b.title.isEmpty() ? b.url.host() : b.title;
        auto *a = m.addAction(QFontMetrics(m.font()).elidedText(name, Qt::ElideRight, 360));
        a->setToolTip(b.url.toString());
        const QUrl url = b.url;
        connect(a, &QAction::triggered, this, [this, url] { open(url); });
    }
    if (all.isEmpty())
        m.addAction("No bookmarks yet: press Ctrl+D on a page")->setEnabled(false);
    m.addSeparator();
    connect(m.addAction("Manage bookmarks…"), &QAction::triggered, this, &Window::manageBookmarks);
    if (QFile::exists(QDir::homePath() + "/.config/chromium/Default/Bookmarks") ||
        QFile::exists(QDir::homePath() + "/.config/chromium/Default/Login Data"))
        connect(m.addAction("Import from Chromium"), &QAction::triggered, this, &Window::importChromium);
    m.exec(bookmarksBtn->mapToGlobal(QPoint(0, bookmarksBtn->height())));
}

// The last pages visited, newest first, with when: the time for today, the day for older ones.
void Window::showHistoryMenu()
{
    QMenu m(this);
    const QDate today = QDate::currentDate();
    const auto recent = parts.history->recent(15);
    for (const auto &v : recent) {
        const QString name = v.title.isEmpty() ? v.url.toDisplayString() : v.title;
        const QDateTime at = QDateTime::fromMSecsSinceEpoch(v.last);
        const QString when = at.date() == today            ? QLocale().toString(at.time(), QLocale::ShortFormat)
                             : at.date() == today.addDays(-1) ? QString("Yesterday")
                                                              : QLocale().toString(at.date(), "MMM d");
        // After the tab, Qt lines it up on the right like a shortcut.
        auto *a = m.addAction(QFontMetrics(m.font()).elidedText(name, Qt::ElideRight, 360) + "\t" + when);
        a->setToolTip(v.url.toDisplayString());
        const QUrl url = v.url;
        connect(a, &QAction::triggered, this, [this, url] { open(url); });
    }
    if (recent.isEmpty())
        m.addAction("No history yet")->setEnabled(false);
    m.setToolTipsVisible(true);
    m.addSeparator();
    connect(m.addAction("Show all history…\tCtrl+H"), &QAction::triggered, this, &Window::showHistory);
    m.exec(historyBtn->mapToGlobal(QPoint(0, historyBtn->height())));
}

void Window::manageBookmarks()
{
    QDialog d(this);
    d.setWindowTitle("Bookmarks");
    d.resize(560, 480);
    auto *lay = new QVBoxLayout(&d);
    auto *list = new QListWidget(&d);
    auto fill = [&] {
        list->clear();
        for (const auto &b : parts.bookmarks->all()) {
            auto *it = new QListWidgetItem(b.title + "\n" + b.url.toString(), list);
            it->setData(Qt::UserRole, b.url);
            it->setData(Qt::UserRole + 1, b.title);
        }
    };
    fill();
    lay->addWidget(list, 1);
    auto *row = new QHBoxLayout();
    auto *openB = new QPushButton("Open", &d), *renameB = new QPushButton("Rename", &d), *delB = new QPushButton("Delete", &d);
    auto *closeB = new QPushButton("Close", &d);
    row->addWidget(openB);
    row->addWidget(renameB);
    row->addWidget(delB);
    row->addStretch(1);
    row->addWidget(closeB);
    lay->addLayout(row);
    auto current = [&]() -> QListWidgetItem * { return list->currentItem(); };
    connect(openB, &QPushButton::clicked, &d, [&] {
        if (auto *it = current()) {
            open(it->data(Qt::UserRole).toUrl());
            d.accept();
        }
    });
    connect(list, &QListWidget::itemDoubleClicked, &d, [&](QListWidgetItem *it) {
        open(it->data(Qt::UserRole).toUrl());
        d.accept();
    });
    connect(renameB, &QPushButton::clicked, &d, [&] {
        auto *it = current();
        if (!it)
            return;
        bool ok = false;
        const QString name = QInputDialog::getText(&d, "Rename", "Name", QLineEdit::Normal, it->data(Qt::UserRole + 1).toString(), &ok);
        if (ok) {
            parts.bookmarks->rename(it->data(Qt::UserRole).toUrl(), name);
            fill();
        }
    });
    connect(delB, &QPushButton::clicked, &d, [&] {
        if (auto *it = current()) {
            parts.bookmarks->remove(it->data(Qt::UserRole).toUrl());
            fill();
        }
    });
    connect(closeB, &QPushButton::clicked, &d, &QDialog::accept);
    d.exec();
}

void Window::showHistory()
{
    if (parts.priv)
        return;
    QDialog d(this);
    d.setWindowTitle("History");
    d.resize(640, 540);
    auto *lay = new QVBoxLayout(&d);
    auto *filter = new QLineEdit(&d);
    filter->setPlaceholderText("Search history");
    lay->addWidget(filter);
    auto *list = new QListWidget(&d);
    lay->addWidget(list, 1);
    auto fill = [&] {
        list->clear();
        const QString f = filter->text().trimmed();
        // Searching uses the address bar's own ranking; an empty search lists the newest first.
        const auto visits = f.isEmpty() ? parts.history->recent(500) : parts.history->suggest(f, 500);
        for (const auto &v : visits) {
            const QString when = QLocale().toString(QDateTime::fromMSecsSinceEpoch(v.last), QLocale::ShortFormat);
            auto *it = new QListWidgetItem((v.title.isEmpty() ? v.url.host() : v.title) + "\n" + when + "   " + v.url.toString(), list);
            it->setData(Qt::UserRole, v.url);
            it->setToolTip(v.url.toString());
        }
        if (!list->count())
            new QListWidgetItem(f.isEmpty() ? "No history yet." : "Nothing matches.", list);
    };
    fill();
    connect(filter, &QLineEdit::textChanged, &d, fill);
    auto *row = new QHBoxLayout();
    auto *openB = new QPushButton("Open", &d), *delB = new QPushButton("Delete", &d), *clearB = new QPushButton("Clear all", &d),
         *closeB = new QPushButton("Close", &d);
    row->addWidget(openB);
    row->addWidget(delB);
    row->addWidget(clearB);
    row->addStretch(1);
    row->addWidget(closeB);
    lay->addLayout(row);
    auto openIt = [&](QListWidgetItem *it) {
        if (it && it->data(Qt::UserRole).isValid()) {
            open(it->data(Qt::UserRole).toUrl());
            d.accept();
        }
    };
    connect(openB, &QPushButton::clicked, &d, [&] { openIt(list->currentItem()); });
    connect(list, &QListWidget::itemActivated, &d, openIt);
    connect(delB, &QPushButton::clicked, &d, [&] {
        if (auto *it = list->currentItem(); it && it->data(Qt::UserRole).isValid()) {
            parts.history->remove(it->data(Qt::UserRole).toUrl());
            fill();
        }
    });
    connect(clearB, &QPushButton::clicked, &d, [&] {
        parts.history->clear();
        mainPage->history()->clear();
        updateButtons();
        fill();
    });
    connect(closeB, &QPushButton::clicked, &d, &QDialog::accept);
    filter->setFocus();
    d.exec();
}

// ------------------------------------------------------------------ downloads

void Window::showDownloads()
{
    auto *pop = new QFrame(this, Qt::Popup);
    pop->setObjectName("bar");
    pop->setAttribute(Qt::WA_DeleteOnClose);
    pop->setMinimumWidth(380);
    auto *lay = new QVBoxLayout(pop);
    lay->setContentsMargins(10, 10, 10, 10);
    auto build = [this, pop, lay] {
        while (auto *item = lay->takeAt(0)) {
            if (item->widget())
                item->widget()->deleteLater();
            else if (item->layout()) {
                while (auto *sub = item->layout()->takeAt(0)) {
                    if (sub->widget())
                        sub->widget()->deleteLater();
                    delete sub;
                }
            }
            delete item;
        }
        const auto items = parts.downloads->items();
        if (items.isEmpty()) {
            auto *l = new QLabel("No downloads yet. They are saved to " + QDir(parts.downloads->folder()).dirName() + ".", pop);
            lay->addWidget(l);
        }
        for (int i = 0; i < items.size() && i < 12; ++i) {
            auto *d = items[i];
            auto *row = new QHBoxLayout();
            QString state;
            switch (d->state()) {
            case QWebEngineDownloadRequest::DownloadInProgress:
                state = d->totalBytes() > 0 ? QString("%1%").arg(100 * d->receivedBytes() / d->totalBytes())
                                            : QLocale().formattedDataSize(d->receivedBytes());
                break;
            case QWebEngineDownloadRequest::DownloadCompleted: state = QLocale().formattedDataSize(d->totalBytes()); break;
            case QWebEngineDownloadRequest::DownloadCancelled: state = "cancelled"; break;
            case QWebEngineDownloadRequest::DownloadInterrupted: state = "failed: " + d->interruptReasonString(); break;
            default: state = "starting"; break;
            }
            auto *name = new QLabel(QFontMetrics(pop->font()).elidedText(d->downloadFileName(), Qt::ElideMiddle, 220) +
                                        "  <span style='color:" + parts.theme->muted.name() + "'>" + state.toHtmlEscaped() + "</span>",
                                    pop);
            row->addWidget(name, 1);
            const QString path = QDir(d->downloadDirectory()).filePath(d->downloadFileName());
            if (d->state() == QWebEngineDownloadRequest::DownloadInProgress) {
                auto *c = new QPushButton("Cancel", pop);
                connect(c, &QPushButton::clicked, d, &QWebEngineDownloadRequest::cancel);
                row->addWidget(c);
            } else if (d->state() == QWebEngineDownloadRequest::DownloadCompleted) {
                auto *o = new QPushButton("Open", pop);
                connect(o, &QPushButton::clicked, pop, [path, pop] { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); pop->close(); });
                auto *f = new QToolButton(pop);
                f->setIcon(Icons::get("folder", parts.theme->fg));
                f->setToolTip("Show in folder");
                f->setAutoRaise(true);
                connect(f, &QToolButton::clicked, pop, [path, pop] {
                    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
                    pop->close();
                });
                row->addWidget(o);
                row->addWidget(f);
            }
            lay->addLayout(row);
        }
        auto *folder = new QPushButton("Open downloads folder", pop);
        connect(folder, &QPushButton::clicked, pop, [this, pop] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(parts.downloads->folder()));
            pop->close();
        });
        lay->addWidget(folder);
        pop->adjustSize();
    };
    build();
    // Progress is redrawn at most twice a second, not on every chunk received.
    auto *tick = new QTimer(pop);
    tick->setInterval(500);
    connect(tick, &QTimer::timeout, pop, build);
    tick->start();
    pop->adjustSize();
    pop->move(downloadsBtn->mapToGlobal(QPoint(downloadsBtn->width() - pop->width(), downloadsBtn->height())));
    pop->show();
}

// ------------------------------------------------------------------ the menus

void Window::showMenu()
{
    QMenu m(this);
    const QString h = host();
    if (!h.isEmpty() && parts.interceptor) {
        const int n = parts.interceptor->blockedCount();
        m.addAction(n ? QString("Blocked %1 ad and tracker requests here").arg(n) : QString("Nothing blocked on this page"))->setEnabled(false);
        auto *ads = m.addAction("Allow ads on " + h);
        ads->setCheckable(true);
        ads->setChecked(parts.sites->adsAllowed(h));
        connect(ads, &QAction::toggled, this, [this, h](bool on) {
            parts.sites->setAdsAllowed(h, on);
            mainPage->triggerAction(QWebEnginePage::Reload);
        });
        m.addSeparator();
    }
    auto *zoom = m.addMenu(QString("Zoom (%1%)").arg(qRound(mainPage->zoomFactor() * 100)));
    connect(zoom->addAction("Zoom in\tCtrl++"), &QAction::triggered, this, [this] { zoomBy(0.1); });
    connect(zoom->addAction("Zoom out\tCtrl+-"), &QAction::triggered, this, [this] { zoomBy(-0.1); });
    connect(zoom->addAction("Actual size\tCtrl+0"), &QAction::triggered, this, [this] { zoomBy(0); });
    connect(m.addAction("Find in page\tCtrl+F"), &QAction::triggered, this, &Window::showFind);
    connect(m.addAction("Full screen\tF11"), &QAction::triggered, this, [this] { toggleFullScreen(!isFullScreen()); });
    m.addSeparator();
    connect(m.addAction("Print…\tCtrl+P"), &QAction::triggered, this, &Window::print);
    connect(m.addAction("Save page\tCtrl+S"), &QAction::triggered, this, [this] { mainPage->triggerAction(QWebEnginePage::SavePage); });
    m.addSeparator();
    if (parts.vault)
        connect(m.addAction("Passwords…"), &QAction::triggered, this, &Window::managePasswords);
    connect(m.addAction("Bookmarks…"), &QAction::triggered, this, &Window::manageBookmarks);
    if (!parts.priv)
        connect(m.addAction("History…\tCtrl+H"), &QAction::triggered, this, &Window::showHistory);
    connect(m.addAction("Import from Chromium"), &QAction::triggered, this, &Window::importChromium);
    if (!parts.priv)
        connect(m.addAction("Clear history"), &QAction::triggered, this, [this] {
            parts.history->clear();
            mainPage->history()->clear();
            parts.profile->clearHttpCache();
            updateButtons();
            Notify::send("History cleared", "Visited pages and the cache are gone.");
        });
    m.addSeparator();
    connect(m.addAction("Inspect\tF12"), &QAction::triggered, this, &Window::inspect);
    if (parts.priv)
        m.addAction("Private: nothing from this session is kept")->setEnabled(false);
    connect(m.addAction("Quit\tCtrl+Q"), &QAction::triggered, this, &Window::close);
    m.exec(menuBtn->mapToGlobal(QPoint(menuBtn->width() - m.sizeHint().width(), menuBtn->height())));
}

void Window::contextMenu(const QPoint &at)
{
    QWebEngineContextMenuRequest *r = view->lastContextMenuRequest();
    if (!r)
        return;
    QMenu m(this);
    auto act = [&](const QString &text, std::function<void()> fn, bool enabled = true) {
        auto *a = m.addAction(text);
        a->setEnabled(enabled);
        connect(a, &QAction::triggered, this, fn);
    };
    auto page = [&](QWebEnginePage::WebAction a) { return [this, a] { mainPage->triggerAction(a); }; };
    const QUrl link = r->linkUrl(), media = r->mediaUrl();
    const bool image = r->mediaType() == QWebEngineContextMenuRequest::MediaTypeImage;
    const bool video = r->mediaType() == QWebEngineContextMenuRequest::MediaTypeVideo ||
                       r->mediaType() == QWebEngineContextMenuRequest::MediaTypeAudio;
    const QString sel = r->selectedText().trimmed();
    const auto flags = r->editFlags();

    if (r->isContentEditable()) {
        act("Undo", page(QWebEnginePage::Undo), flags & QWebEngineContextMenuRequest::CanUndo);
        act("Redo", page(QWebEnginePage::Redo), flags & QWebEngineContextMenuRequest::CanRedo);
        m.addSeparator();
        act("Cut", page(QWebEnginePage::Cut), flags & QWebEngineContextMenuRequest::CanCut);
        act("Copy", page(QWebEnginePage::Copy), flags & QWebEngineContextMenuRequest::CanCopy);
        act("Paste", page(QWebEnginePage::Paste), flags & QWebEngineContextMenuRequest::CanPaste);
        act("Select all", page(QWebEnginePage::SelectAll), flags & QWebEngineContextMenuRequest::CanSelectAll);
        if (parts.vault && keyAct->isVisible()) {
            m.addSeparator();
            act("Fill saved login…", [this] { pickLogin(); });
        }
    } else {
        if (link.isValid() && !link.isEmpty()) {
            act("Open link", [this, link] { open(link); });
            act("Copy link", page(QWebEnginePage::CopyLinkToClipboard));
            act("Download link", page(QWebEnginePage::DownloadLinkToDisk));
            m.addSeparator();
        }
        if (image && media.isValid()) {
            act("Open image", [this, media] { open(media); });
            act("Copy image", page(QWebEnginePage::CopyImageToClipboard));
            act("Save image", page(QWebEnginePage::DownloadImageToDisk));
            act("Copy image address", page(QWebEnginePage::CopyImageUrlToClipboard));
            m.addSeparator();
        }
        if (video && media.isValid()) {
            act("Save video", page(QWebEnginePage::DownloadMediaToDisk));
            act("Copy video address", page(QWebEnginePage::CopyMediaUrlToClipboard));
            m.addSeparator();
        }
        if (!sel.isEmpty()) {
            act("Copy", page(QWebEnginePage::Copy));
            const QString shown = QFontMetrics(m.font()).elidedText(sel.simplified(), Qt::ElideRight, 220);
            act("Search the web for “" + shown + "”", [this, sel] {
                open(Input::resolve(sel.simplified() + " ", parts.config.search));
            });
            if (!parts.priv)
                act("Ask Claude about “" + shown + "”", [this] {
                    showChat(true);
                    chatPanel()->send("Explain the selected text.");
                });
            m.addSeparator();
        }
        act("Back", page(QWebEnginePage::Back), mainPage->history()->canGoBack());
        act("Forward", page(QWebEnginePage::Forward), mainPage->history()->canGoForward());
        act("Reload", page(QWebEnginePage::Reload));
        m.addSeparator();
        if (mainPage->url().scheme() != "orca")
            act(parts.bookmarks->has(mainPage->url()) ? "Remove bookmark" : "Bookmark this page", [this] { toggleBookmark(); });
        const QUrl here = mainPage->url();
        const QStringList notHome = {"view-source", "data", "about", "devtools", "chrome"};
        if (!parts.priv && here.isValid() && !notHome.contains(here.scheme()) && here != QUrl(parts.config.home))
            act("Set as home page", [this, here] { setHome(here); });
        if (!parts.priv)
            act("Summarize with Claude", [this] {
                showChat(true);
                chatPanel()->send("Summarize this page.");
            });
        act("Save page", page(QWebEnginePage::SavePage));
        act("Print…", [this] { print(); });
        act("View source", [this] { open(QUrl("view-source:" + mainPage->url().toString())); },
            mainPage->url().scheme() != "view-source");
    }
    m.addSeparator();
    act("Inspect", [this] {
        inspect();
        mainPage->triggerAction(QWebEnginePage::InspectElement);
    });
    m.exec(at);
}

void Window::importChromium()
{
    const auto got = parts.vault ? Chromium::importAll(*parts.bookmarks, *parts.vault, Chromium::profileDir(), Chromium::safeStorage())
                                 : Chromium::Imported{parts.bookmarks->importChromium(Chromium::profileDir() + "/Bookmarks"), 0};
    const QString body = Chromium::summary(got);
    Notify::send("Imported from Chromium", body);
    ask("Imported from Chromium: " + body, {{"OK", [this] { hideBar(); }, true}});
    fillFor(mainPage->url());
}

// ------------------------------------------------------------------ find, popups, inspect, print, fullscreen

void Window::showFind()
{
    findBar->show();
    findEdit->setFocus();
    findEdit->selectAll();
    find();
}

void Window::closeFind()
{
    findBar->hide();
    mainPage->findText(QString());
    view->setFocus();
}

void Window::find(bool backwards)
{
    if (!findBar->isVisible()) {
        showFind();
        return;
    }
    mainPage->findText(findEdit->text(), backwards ? QWebEnginePage::FindBackward : QWebEnginePage::FindFlags());
}

void Window::openPopup(Page *p)
{
    closePopup();
    panelPage = p;
    p->settings()->setAttribute(QWebEngineSettings::ScrollAnimatorEnabled, false);
    panelView->setPage(p);
    // A popup's own new-tab links load in the popup, and its "close" ends it.
    connect(p, &Page::wantsUrl, p, [p](const QUrl &u) { p->load(u); });
    connect(p, &QWebEnginePage::windowCloseRequested, this, &Window::closePopup);
    connect(p, &QWebEnginePage::geometryChangeRequested, this, [this](const QRect &g) {
        if (g.width() > 100 && g.height() > 100)
            panel->resize(std::min(g.width(), panel->parentWidget()->width() - 40),
                          std::min(g.height() + 34, panel->parentWidget()->height() - 40));
        panel->move((panel->parentWidget()->width() - panel->width()) / 2, 20);
    });
    QWidget *stage = panel->parentWidget();
    panel->resize(std::min(520, stage->width() - 40), std::min(680, stage->height() - 40));
    panel->move((stage->width() - panel->width()) / 2, 20);
    panel->show();
    panel->raise();
    panelView->setFocus();
}

void Window::closePopup()
{
    if (!panel->isVisible() && !panelPage)
        return;
    panel->hide();
    panelView->setPage(nullptr);
    if (panelPage)
        panelPage->deleteLater();      // its page process goes with it
    panelPage = nullptr;
    view->setFocus();
}

// ------------------------------------------------------------------ Claude

ChatPanel *Window::chatPanel()
{
    if (!chat) {
        chatDock = new QDockWidget("Claude", this);
        chatDock->setObjectName("chatDock");
        chatDock->setFeatures(QDockWidget::DockWidgetClosable);
        chat = new ChatPanel(assistant, parts.priv, chatDock);
        chat->onAsk = [this](const QString &q) { askClaude(q); };
        chat->onLink = [this](const QUrl &u) {
            if (u.scheme() == "http" || u.scheme() == "https")
                open(u);
        };
        chatDock->setWidget(chat);
        addDockWidget(Qt::RightDockWidgetArea, chatDock);
        connect(chatDock, &QDockWidget::visibilityChanged, this, [this](bool on) { claudeBtn->setChecked(on); });
        chatDock->hide();
    }
    return chat;
}

void Window::showChat(bool on)
{
    ChatPanel *c = chatPanel();
    if (!on) {
        chatDock->hide();
        view->setFocus();
        return;
    }
    if (!chatDock->isVisible()) {
        chatDock->show();
        resizeDocks({chatDock}, {std::clamp(width() / 3, 320, 520)}, Qt::Horizontal);
    }
    c->focusInput();
}

// The page is read only now, when someone asks: its address, title, visible text and selection.
// The script runs in orca's own world, so the page's scripts can't see it or change what it returns.
void Window::askClaude(const QString &question)
{
    if (parts.priv)
        return;
    static const QString read = QStringLiteral(
        "(() => ({url: location.href, title: document.title,"
        " text: document.body ? document.body.innerText : '',"
        " selection: String(window.getSelection ? window.getSelection() : '')}))()");
    QPointer<Window> self(this);
    mainPage->runJavaScript(read, QWebEngineScript::ApplicationWorld, [self, question](const QVariant &v) {
        if (!self)
            return;
        const QVariantMap m = v.toMap();
        PageText p;
        p.url = m.value("url").toString();
        p.title = m.value("title").toString();
        p.text = m.value("text").toString();
        p.selection = m.value("selection").toString();
        if (p.url.isEmpty())
            p.url = self->mainPage->url().toString();       // a page with no script access (a PDF, say)
        self->assistant->ask(question, p);
    });
}

void Window::inspect()
{
    if (!devDock) {
        devDock = new QDockWidget("Inspect", this);
        devDock->setFeatures(QDockWidget::DockWidgetClosable);
        devView = new QWebEngineView(devDock);
        devDock->setWidget(devView);
        addDockWidget(Qt::BottomDockWidgetArea, devDock);
        connect(devDock, &QDockWidget::visibilityChanged, this, [this](bool on) {
            // DevTools is a whole second page: drop it when its dock closes.
            if (!on && devView->page()) {
                mainPage->setDevToolsPage(nullptr);
                devView->page()->deleteLater();
                devView->setPage(nullptr);
            }
        });
    }
    if (!devView->page() || devView->page() == nullptr || !mainPage->devToolsPage()) {
        auto *dp = new QWebEnginePage(parts.profile, devView);
        devView->setPage(dp);
        mainPage->setDevToolsPage(dp);
    }
    devDock->show();
    resizeDocks({devDock}, {height() / 3}, Qt::Vertical);
}

void Window::print()
{
    auto *printer = new QPrinter(QPrinter::HighResolution);
    QPrintDialog dlg(printer, this);
    if (dlg.exec() != QDialog::Accepted) {
        delete printer;
        return;
    }
    connect(view, &QWebEngineView::printFinished, this, [printer](bool) { delete printer; }, Qt::SingleShotConnection);
    view->print(printer);
}

void Window::toggleFullScreen(bool on)
{
    if (on == isFullScreen())
        return;
    chrome->setVisible(!on);
    status->setVisible(!on);
    if (on) {
        wasMaximized = isMaximized();
        showFullScreen();
    } else {
        mainPage->triggerAction(QWebEnginePage::ExitFullScreen);     // if a video asked for it, tell the page it is over
        wasMaximized ? showMaximized() : showNormal();
    }
}

// ------------------------------------------------------------------ events

// Esc belongs to the page (closing a site's own dialog, say) unless orca has something of its own to close.
bool Window::escape()
{
    if (isFullScreen())
        toggleFullScreen(false);
    else if (panel->isVisible())
        closePopup();
    else if (findBar->isVisible())
        closeFind();
    else if (bar->isVisible())
        hideBar();
    else if (loading)
        mainPage->triggerAction(QWebEnginePage::Stop);
    else
        return false;
    return true;
}

bool Window::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape && mainPage && panel) {
        QWidget *w = qobject_cast<QWidget *>(o);
        if (w && w->window() == this && o != address && o != findEdit && escape())
            return true;
    }
    if (e->type() == QEvent::MouseButtonPress) {
        auto *me = static_cast<QMouseEvent *>(e);
        if (me->button() == Qt::BackButton || me->button() == Qt::ForwardButton) {
            QWidget *w = qobject_cast<QWidget *>(o);
            if (w && w->window() == this && mainPage) {
                mainPage->triggerAction(me->button() == Qt::BackButton ? QWebEnginePage::Back : QWebEnginePage::Forward);
                return true;
            }
        }
    }
    if (address && o == address) {
        // The suggestions list opening and closing moves focus out and back in with PopupFocusReason.
        // That is still the same typing, so it neither selects what's typed nor puts the page's URL back.
        if (e->type() == QEvent::FocusIn && static_cast<QFocusEvent *>(e)->reason() != Qt::PopupFocusReason)
            QTimer::singleShot(0, address, &QLineEdit::selectAll);
        else if (e->type() == QEvent::FocusOut && static_cast<QFocusEvent *>(e)->reason() != Qt::PopupFocusReason)
            showUrl();
        else if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape) {
            completer->popup()->hide();
            address->clearFocus();
            showUrl();
            view->setFocus();
            return true;
        }
    }
    if (findEdit && o == findEdit && e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape) {
        closeFind();
        return true;
    }
    if (panel && o == panel->parentWidget() && e->type() == QEvent::Resize && panel->isVisible()) {
        QWidget *stage = panel->parentWidget();
        panel->resize(std::min(panel->width(), stage->width() - 40), std::min(panel->height(), stage->height() - 40));
        panel->move((stage->width() - panel->width()) / 2, 20);
    }
    return QMainWindow::eventFilter(o, e);
}
