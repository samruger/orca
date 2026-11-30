#pragma once
#include "vault.h"
#include <QByteArray>
#include <QList>
#include <QString>

// Reading Chromium's saved passwords so they can come along. Chromium on Linux encrypts each one with a key kept
// in the same keyring; with that key they decrypt here, and nothing is changed on Chromium's side.
namespace Chromium {
QByteArray decrypt(const QByteArray &value, const QByteArray &safeStoragePassword);
QList<Login> readLogins(const QString &loginDataPath, const QByteArray &safeStoragePassword);
QByteArray safeStorage();
}
