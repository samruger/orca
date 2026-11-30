#pragma once
#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QPalette>
#include <QString>
#include <QTimer>

// The colors of the current Omarchy theme, read from its colors.toml and followed live.
class Theme : public QObject {
    Q_OBJECT
public:
    explicit Theme(const QString &dir = defaultDir(), QObject *parent = nullptr);
    static QString defaultDir();

    // Reads `key = "#rrggbb"` lines. A text with no background is taken for a file caught mid-switch and changes
    // nothing; otherwise each color it names replaces the old one and the rest stay.
    bool parse(const QString &tomlText);
    QString styleSheet() const;
    QPalette palette() const;

    QColor bg{"#1a1b26"}, bg2{"#24283b"}, fg{"#a9b1d6"}, muted{"#565f89"}, accent{"#7aa2f7"}, red{"#f7768e"},
        green{"#9ece6a"}, yellow{"#e0af68"};
    bool dark = true;

signals:
    void changed();

private:
    void reload();
    void watch();
    QString dir;
    QFileSystemWatcher watcher;
    QTimer settle;
};
