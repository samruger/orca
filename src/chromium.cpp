#include "chromium.h"
#include <QDir>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUuid>
// GLib names a struct field "signals", which Qt defines as a macro: hide the macro while libsecret is read.
#pragma push_macro("signals")
#undef signals
#include <libsecret/secret.h>
#pragma pop_macro("signals")
#include <openssl/evp.h>

namespace Chromium {

QByteArray decrypt(const QByteArray &value, const QByteArray &safeStorage)
{
    QByteArray password;
    if (value.startsWith("v11"))
        password = safeStorage;
    else if (value.startsWith("v10"))
        password = "peanuts";               // what Chromium used before it kept a key in the keyring
    else
        return QByteArray();
    const QByteArray data = value.mid(3);
    if (data.isEmpty() || data.size() % 16 != 0 || password.isEmpty())
        return QByteArray();
    unsigned char key[16];
    PKCS5_PBKDF2_HMAC_SHA1(password.constData(), password.size(), reinterpret_cast<const unsigned char *>("saltysalt"), 9, 1,
                           16, key);
    unsigned char iv[16];
    memset(iv, ' ', 16);
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    QByteArray out(data.size() + 16, 0);
    int n = 0, m = 0;
    bool ok = EVP_DecryptInit_ex(ctx, EVP_aes_128_cbc(), nullptr, key, iv) == 1 &&
              EVP_DecryptUpdate(ctx, reinterpret_cast<unsigned char *>(out.data()), &n,
                                reinterpret_cast<const unsigned char *>(data.constData()), data.size()) == 1 &&
              EVP_DecryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(out.data()) + n, &m) == 1;
    EVP_CIPHER_CTX_free(ctx);
    if (!ok)
        return QByteArray();
    out.resize(n + m);
    return out;
}

QList<Login> readLogins(const QString &path, const QByteArray &safeStorage)
{
    QList<Login> out;
    if (!QFile::exists(path))
        return out;
    // Chromium keeps the database locked while it runs: read a copy.
    QTemporaryDir tmp;
    const QString copy = tmp.filePath("Login Data");
    if (!QFile::copy(path, copy))
        return out;
    const QString conn = "chromium-" + QUuid::createUuid().toString(QUuid::WithoutBraces);
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", conn);
        db.setDatabaseName(copy);
        db.setConnectOptions("QSQLITE_OPEN_READONLY");
        if (db.open()) {
            QSqlQuery q(db);
            if (q.exec("SELECT origin_url, username_value, password_value FROM logins WHERE blacklisted_by_user = 0")) {
                while (q.next()) {
                    const QString origin = Passwords::originOf(q.value(0).toString());
                    const QByteArray pw = decrypt(q.value(2).toByteArray(), safeStorage);
                    if (origin.isEmpty() || pw.isEmpty())
                        continue;
                    out << Login{origin, q.value(1).toString(), QString::fromUtf8(pw)};
                }
            }
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(conn);
    return out;
}

static QByteArray lookup(const char *schemaName)
{
    const SecretSchema s = {schemaName, SECRET_SCHEMA_DONT_MATCH_NAME,
                            {{"application", SECRET_SCHEMA_ATTRIBUTE_STRING}, {nullptr, SECRET_SCHEMA_ATTRIBUTE_STRING}},
                            0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    GError *err = nullptr;
    gchar *pw = secret_password_lookup_sync(&s, nullptr, &err, "application", "chromium", nullptr);
    if (err)
        g_error_free(err);
    const QByteArray out = pw ? QByteArray(pw) : QByteArray();
    if (pw)
        secret_password_free(pw);
    return out;
}

QByteArray safeStorage()
{
    QByteArray k = lookup("chrome_libsecret_os_crypt_password_v2");
    return k.isEmpty() ? lookup("chrome_libsecret_os_crypt_password_v1") : k;
}

QString profileDir() { return QDir::homePath() + "/.config/chromium/Default"; }

QString summary(const Imported &got)
{
    QString s = QString("%1 bookmark%2").arg(got.bookmarks).arg(got.bookmarks == 1 ? "" : "s");
    if (got.logins >= 0)
        return s + QString(" and %1 password%2 added.").arg(got.logins).arg(got.logins == 1 ? "" : "s");
    return s + " added; Chromium's passwords could not be read (its key is not in the keyring).";
}

Imported importAll(Bookmarks &bookmarks, Vault &vault, const QString &dir, const QByteArray &key)
{
    Imported out;
    out.bookmarks = bookmarks.importChromium(dir + "/Bookmarks");
    const QString logins = dir + "/Login Data";
    if (!QFile::exists(logins))
        return out;
    if (key.isEmpty()) {
        out.logins = -1;
        return out;
    }
    for (const auto &l : readLogins(logins, key))
        if (Passwords::offerFor(vault, l, false) != Offer::None && vault.save(l))
            ++out.logins;
    return out;
}

}
