#pragma once
#include <QString>

// The settings in ~/.config/orca/config.json. Anything missing or of the wrong type keeps its default.
struct Config {
    QString home = "orca://home";
    QString search = "https://duckduckgo.com/?q=%s";
    QString downloads;
    QString blocklist = "https://raw.githubusercontent.com/StevenBlack/hosts/master/hosts";
    int cacheMB = 200;

    static Config load(const QString &path);
    // Writes "home" into the file at path and keeps every other setting there. orca's own start page is the
    // default, so choosing it removes the key instead.
    static bool saveHome(const QString &path, const QString &home);
    static QString defaultPath();
};
