#pragma once
#include "vault.h"
#include "store.h"
#include <QByteArray>
#include <QList>
#include <QString>

// Reading Chromium's saved passwords so they can come along. Chromium on Linux encrypts each one with a key kept
// in the same keyring; with that key they decrypt here, and nothing is changed on Chromium's side.
namespace Chromium {
QByteArray decrypt(const QByteArray &value, const QByteArray &safeStoragePassword);
QList<Login> readLogins(const QString &loginDataPath, const QByteArray &safeStoragePassword);
QByteArray safeStorage();

// Everything in one step, from a Chromium profile folder (…/chromium/Default): bookmarks not already here, and
// passwords not already saved as they are. logins is -1 when Chromium's key could not be had.
struct Imported {
    int bookmarks = 0;
    int logins = 0;
};
QString profileDir();                    // ~/.config/chromium/Default
QString summary(const Imported &got);    // "3 bookmarks and 12 passwords added."
Imported importAll(Bookmarks &bookmarks, Vault &vault, const QString &profileDir, const QByteArray &safeStorage);
}
