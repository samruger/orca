// The password half of the window: offering to save after a sign-in, filling saved logins, and managing them.
#include "chromium.h"
#include "page.h"
#include "store.h"
#include "theme.h"
#include "vault.h"
#include "window.h"
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QFile>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWebChannel>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>

static QString js(const QString &s)
{
    return QString::fromUtf8(QJsonDocument(QJsonArray{s}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
}

Bridge::Bridge(Window *w) : QObject(w), window(w) {}

void Bridge::submitted(const QString &origin, const QString &user, const QString &password)
{
    window->offerSave(origin, user, password);
}

void Bridge::ready(const QString &origin) { window->helperReady(origin); }
void Bridge::wantFill(const QString &origin) { window->fillOnRequest(origin); }

void Window::helperReady(const QString &origin)
{
    // Only the page in view, not a frame of some other site inside it.
    if (origin == Passwords::originOf(mainPage->url().toString()))
        fillFor(mainPage->url());
}

void Window::fillOnRequest(const QString &origin)
{
    if (!parts.vault || origin != Passwords::originOf(mainPage->url().toString()))
        return;
    const auto logins = parts.vault->find(origin);
    if (logins.size() == 1)
        mainPage->runJavaScript("window.__orcaFill && window.__orcaFill(" + js(logins[0].user) + ", " + js(logins[0].password) + ")",
                                QWebEngineScript::ApplicationWorld);
    else if (logins.size() > 1)
        pickLogin();                    // several: the person picks which, from a list at the pointer
}

void Window::setupPasswords()
{
    if (!parts.vault)
        return;
    QFile channelJs(":/qtwebchannel/qwebchannel.js"), formsJs(":/orca/forms.js");
    if (!channelJs.open(QIODevice::ReadOnly) || !formsJs.open(QIODevice::ReadOnly))
        return;
    QWebEngineScript s;
    s.setName("orca-forms");
    s.setSourceCode(QString::fromUtf8(channelJs.readAll() + "\n" + formsJs.readAll()));
    s.setInjectionPoint(QWebEngineScript::DocumentReady);
    s.setWorldId(QWebEngineScript::ApplicationWorld);
    s.setRunsOnSubFrames(true);
    mainPage->scripts().insert(s);
    auto *channel = new QWebChannel(this);
    channel->registerObject("orca", new Bridge(this));
    mainPage->setWebChannel(channel, QWebEngineScript::ApplicationWorld);
}

void Window::offerSave(const QString &origin, const QString &user, const QString &password)
{
    if (!parts.vault || parts.priv)
        return;
    const QString site = QUrl(origin).host();
    const Login login{origin, user, password};
    const Offer offer = Passwords::offerFor(*parts.vault, login, parts.sites->neverSave(site));
    if (offer == Offer::None)
        return;
    const QString who = user.isEmpty() ? QString("your password") : "the password for " + user;
    ask(offer == Offer::Update ? "Update " + who + " on " + site + "?" : "Save " + who + " on " + site + "?",
        {{offer == Offer::Update ? "Update" : "Save", [this, login] {
              parts.vault->save(login);
              hideBar();
              fillFor(mainPage->url());
          }, true},
         {"Never for this site", [this, site] { parts.sites->setNeverSave(site, true); hideBar(); }}},
        "key");
}

void Window::fillFor(const QUrl &url)
{
    if (!parts.vault) {
        keyAct->setVisible(false);
        return;
    }
    // Only the key icon: nothing is filled until the person goes to the form (see fillOnRequest).
    keyAct->setVisible(!parts.vault->find(Passwords::originOf(url.toString())).isEmpty());
}

void Window::pickLogin()
{
    const auto logins = parts.vault ? parts.vault->find(Passwords::originOf(mainPage->url().toString())) : QList<Login>();
    if (logins.isEmpty())
        return;
    QMenu m(this);
    for (const auto &l : logins) {
        auto *a = m.addAction(l.user.isEmpty() ? QString("(no username)") : l.user);
        connect(a, &QAction::triggered, this, [this, l] {
            mainPage->runJavaScript("window.__orcaFill && window.__orcaFill(" + js(l.user) + ", " + js(l.password) + ")",
                                    QWebEngineScript::ApplicationWorld);
        });
    }
    m.exec(QCursor::pos());
}

void Window::managePasswords()
{
    QDialog d(this);
    d.setWindowTitle("Passwords");
    d.resize(560, 480);
    auto *lay = new QVBoxLayout(&d);
    auto *filter = new QLineEdit(&d);
    filter->setPlaceholderText("Search sites and usernames");
    lay->addWidget(filter);
    auto *list = new QListWidget(&d);
    lay->addWidget(list, 1);
    QList<Login> logins;
    auto fill = [&] {
        logins = parts.vault->all();
        list->clear();
        const QString f = filter->text().trimmed().toLower();
        for (const auto &l : logins) {
            const QString text = QUrl(l.origin).host() + "\n" + (l.user.isEmpty() ? QString("(no username)") : l.user);
            if (!f.isEmpty() && !text.toLower().contains(f))
                continue;
            auto *it = new QListWidgetItem(text, list);
            it->setData(Qt::UserRole, l.origin);
            it->setData(Qt::UserRole + 1, l.user);
        }
        if (!list->count())
            new QListWidgetItem(logins.isEmpty() ? "No saved passwords yet." : "Nothing matches.", list);
    };
    fill();
    connect(filter, &QLineEdit::textChanged, &d, fill);
    auto *row = new QHBoxLayout();
    auto *copy = new QPushButton("Copy password", &d), *copyUser = new QPushButton("Copy username", &d),
         *del = new QPushButton("Delete", &d), *closeB = new QPushButton("Close", &d);
    row->addWidget(copy);
    row->addWidget(copyUser);
    row->addWidget(del);
    row->addStretch(1);
    row->addWidget(closeB);
    lay->addLayout(row);
    connect(copy, &QPushButton::clicked, &d, [&] {
        if (auto *it = list->currentItem(); it && it->data(Qt::UserRole).isValid())
            QApplication::clipboard()->setText(parts.vault->password(it->data(Qt::UserRole).toString(), it->data(Qt::UserRole + 1).toString()));
    });
    connect(copyUser, &QPushButton::clicked, &d, [&] {
        if (auto *it = list->currentItem(); it && it->data(Qt::UserRole).isValid())
            QApplication::clipboard()->setText(it->data(Qt::UserRole + 1).toString());
    });
    connect(del, &QPushButton::clicked, &d, [&] {
        if (auto *it = list->currentItem(); it && it->data(Qt::UserRole).isValid()) {
            parts.vault->remove(it->data(Qt::UserRole).toString(), it->data(Qt::UserRole + 1).toString());
            fill();
            fillFor(mainPage->url());
        }
    });
    connect(closeB, &QPushButton::clicked, &d, &QDialog::accept);
    d.exec();
}

