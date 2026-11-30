#pragma once
#include <QList>
#include <QString>

// One saved login. origin is scheme://host[:port], the part of a URL a login belongs to.
struct Login {
    QString origin, user, password;
};

// Where passwords live. all() lists what is saved without the passwords themselves.
class Vault {
public:
    virtual ~Vault() = default;
    virtual QList<Login> find(const QString &origin) = 0;
    virtual QList<Login> all() = 0;
    virtual bool save(const Login &login) = 0;           // replaces the same origin and user
    virtual bool remove(const QString &origin, const QString &user) = 0;
    virtual QString password(const QString &origin, const QString &user) = 0;
};

// For tests: a vault that forgets everything when it goes.
class MemoryVault : public Vault {
public:
    QList<Login> find(const QString &origin) override;
    QList<Login> all() override;
    bool save(const Login &login) override;
    bool remove(const QString &origin, const QString &user) override;
    QString password(const QString &origin, const QString &user) override;

private:
    QList<Login> logins;
};

// The system keyring (GNOME Keyring, through libsecret). A tag keeps a separate set of items, for tests.
class KeyringVault : public Vault {
public:
    explicit KeyringVault(const QString &tag = QString()) : tag(tag) {}
    QList<Login> find(const QString &origin) override;
    QList<Login> all() override;
    bool save(const Login &login) override;
    bool remove(const QString &origin, const QString &user) override;
    QString password(const QString &origin, const QString &user) override;

private:
    QString tag;
};

enum class Offer { None, Save, Update };

namespace Passwords {
// What to ask after a sign-in: nothing (no password, already saved, or the site said never), save, or update.
Offer offerFor(Vault &vault, const Login &login, bool never);
QString originOf(const QString &url);
}
