#include "vault.h"
#include <QUrl>
// GLib names a struct field "signals", which Qt defines as a macro: hide the macro while libsecret is read.
#pragma push_macro("signals")
#undef signals
#include <libsecret/secret.h>
#pragma pop_macro("signals")

// ------------------------------------------------------------------ memory

QList<Login> MemoryVault::find(const QString &origin)
{
    QList<Login> out;
    for (const auto &l : logins)
        if (l.origin == origin)
            out << l;
    return out;
}

QList<Login> MemoryVault::all()
{
    QList<Login> out;
    for (const auto &l : logins)
        out << Login{l.origin, l.user, QString()};
    return out;
}

bool MemoryVault::save(const Login &login)
{
    for (auto &l : logins)
        if (l.origin == login.origin && l.user == login.user) {
            l.password = login.password;
            return true;
        }
    logins << login;
    return true;
}

bool MemoryVault::remove(const QString &origin, const QString &user)
{
    return logins.removeIf([&](const Login &l) { return l.origin == origin && l.user == user; }) > 0;
}

QString MemoryVault::password(const QString &origin, const QString &user)
{
    for (const auto &l : logins)
        if (l.origin == origin && l.user == user)
            return l.password;
    return QString();
}

// ------------------------------------------------------------------ keyring

static const SecretSchema *schema()
{
    static const SecretSchema s = {"org.orca.Password",
                                   SECRET_SCHEMA_NONE,
                                   {{"origin", SECRET_SCHEMA_ATTRIBUTE_STRING},
                                    {"user", SECRET_SCHEMA_ATTRIBUTE_STRING},
                                    {"tag", SECRET_SCHEMA_ATTRIBUTE_STRING},
                                    {nullptr, SECRET_SCHEMA_ATTRIBUTE_STRING}},
                                   0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    return &s;
}

// The attributes to match: the tag is always one of them, so real items ("") and test items never mix.
static GHashTable *attrs(const QString &tag, const QString &origin = QString(), const QString &user = QString(), bool withUser = false)
{
    GHashTable *h = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    g_hash_table_insert(h, g_strdup("tag"), g_strdup(tag.toUtf8().constData()));
    if (!origin.isNull())
        g_hash_table_insert(h, g_strdup("origin"), g_strdup(origin.toUtf8().constData()));
    if (withUser)
        g_hash_table_insert(h, g_strdup("user"), g_strdup(user.toUtf8().constData()));
    return h;
}

static QList<Login> search(const QString &tag, const QString &origin, bool withSecrets)
{
    QList<Login> out;
    GHashTable *h = attrs(tag, origin);
    GError *err = nullptr;
    // No unlocking here: this runs on every page load, and a locked keyring would ask each time.
    const int flags = SECRET_SEARCH_ALL | (withSecrets ? SECRET_SEARCH_LOAD_SECRETS : 0);
    GList *items = secret_service_search_sync(nullptr, schema(), h, SecretSearchFlags(flags), nullptr, &err);
    g_hash_table_unref(h);
    if (err) {
        g_error_free(err);
        return out;
    }
    for (GList *i = items; i; i = i->next) {
        auto *item = SECRET_ITEM(i->data);
        GHashTable *a = secret_item_get_attributes(item);
        Login l;
        l.origin = QString::fromUtf8(static_cast<const char *>(g_hash_table_lookup(a, "origin")));
        l.user = QString::fromUtf8(static_cast<const char *>(g_hash_table_lookup(a, "user")));
        if (withSecrets)
            if (SecretValue *v = secret_item_get_secret(item)) {
                l.password = QString::fromUtf8(secret_value_get_text(v));
                secret_value_unref(v);
            }
        g_hash_table_unref(a);
        out << l;
    }
    g_list_free_full(items, g_object_unref);
    return out;
}

QList<Login> KeyringVault::find(const QString &origin) { return search(tag, origin, true); }

QList<Login> KeyringVault::all()
{
    QList<Login> out = search(tag, QString(), false);
    std::sort(out.begin(), out.end(), [](const Login &a, const Login &b) {
        return a.origin == b.origin ? a.user < b.user : a.origin < b.origin;
    });
    return out;
}

bool KeyringVault::save(const Login &l)
{
    GHashTable *h = attrs(tag, l.origin, l.user, true);
    const QString label = "orca: " + (l.user.isEmpty() ? QString("login") : l.user) + " on " + QUrl(l.origin).host();
    GError *err = nullptr;
    // Storing under the same attributes replaces the old item instead of adding a second one.
    const gboolean ok = secret_password_storev_sync(schema(), h, SECRET_COLLECTION_DEFAULT, label.toUtf8().constData(),
                                                   l.password.toUtf8().constData(), nullptr, &err);
    g_hash_table_unref(h);
    if (err)
        g_error_free(err);
    return ok;
}

bool KeyringVault::remove(const QString &origin, const QString &user)
{
    GHashTable *h = attrs(tag, origin, user, true);
    GError *err = nullptr;
    const gboolean ok = secret_password_clearv_sync(schema(), h, nullptr, &err);
    g_hash_table_unref(h);
    if (err)
        g_error_free(err);
    return ok;
}

QString KeyringVault::password(const QString &origin, const QString &user)
{
    GHashTable *h = attrs(tag, origin, user, true);
    GError *err = nullptr;
    gchar *pw = secret_password_lookupv_sync(schema(), h, nullptr, &err);
    g_hash_table_unref(h);
    if (err)
        g_error_free(err);
    const QString out = pw ? QString::fromUtf8(pw) : QString();
    if (pw)
        secret_password_free(pw);
    return out;
}

// ------------------------------------------------------------------ offers

Offer Passwords::offerFor(Vault &vault, const Login &login, bool never)
{
    if (never || login.password.isEmpty())
        return Offer::None;
    for (const auto &l : vault.find(login.origin))
        if (l.user == login.user)
            return l.password == login.password ? Offer::None : Offer::Update;
    return Offer::Save;
}

QString Passwords::originOf(const QString &url)
{
    const QUrl u(url);
    if (!u.isValid() || u.host().isEmpty())
        return QString();
    return u.adjusted(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::RemoveUserInfo).toString();
}
