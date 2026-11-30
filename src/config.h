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
    static QString defaultPath();
};
