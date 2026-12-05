#include "theme.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

QString Theme::defaultDir() { return QDir::homePath() + "/.local/state/omarchy/current/theme"; }

Theme::Theme(const QString &dir, QObject *parent) : QObject(parent), dir(dir)
{
    QFile f(dir + "/colors.toml");
    if (f.open(QIODevice::ReadOnly))
        parse(QString::fromUtf8(f.readAll()));
    // A theme switch writes several files and swaps symlinks: wait for it to finish before reading.
    settle.setSingleShot(true);
    settle.setInterval(200);
    connect(&settle, &QTimer::timeout, this, &Theme::reload);
    connect(&watcher, &QFileSystemWatcher::fileChanged, &settle, qOverload<>(&QTimer::start));
    connect(&watcher, &QFileSystemWatcher::directoryChanged, &settle, qOverload<>(&QTimer::start));
    watch();
}

void Theme::watch()
{
    // The file, its folder, and the folder above it: a switch can replace any of the three, and a watch on a
    // replaced path goes quiet, so every path is armed again after each change.
    const QStringList want = {dir + "/colors.toml", dir, QFileInfo(dir).absolutePath()};
    if (!watcher.files().isEmpty())
        watcher.removePaths(watcher.files());
    if (!watcher.directories().isEmpty())
        watcher.removePaths(watcher.directories());
    for (const auto &p : want)
        if (QFileInfo::exists(p))
            watcher.addPath(p);
}

void Theme::reload()
{
    watch();
    QFile f(dir + "/colors.toml");
    if (!f.open(QIODevice::ReadOnly))
        return;
    if (parse(QString::fromUtf8(f.readAll())))
        emit changed();
}

bool Theme::parse(const QString &text)
{
    static const QRegularExpression line(R"(^\s*([a-z_]+)\s*=\s*"([^"]*)\"\s*$)", QRegularExpression::MultilineOption);
    QHash<QString, QString> v;
    for (auto it = line.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        v.insert(m.captured(1), m.captured(2));
    }
    const QColor b(v.value("background"));
    if (!b.isValid())
        return false;
    auto take = [&](const char *key, QColor &into) {
        const QColor c(v.value(key));
        if (c.isValid())
            into = c;
    };
    bg = b;
    take("lighter_background", bg2);
    take("foreground", fg);
    take("dark_foreground", muted);
    take("accent", accent);
    take("red", red);
    take("green", green);
    take("yellow", yellow);
    if (v.contains("mode"))
        dark = v.value("mode") != "light";
    else
        dark = bg.lightnessF() < 0.5;
    return true;
}

QPalette Theme::palette() const
{
    QPalette p;
    p.setColor(QPalette::Window, bg);
    p.setColor(QPalette::Base, bg2);
    p.setColor(QPalette::AlternateBase, bg);
    p.setColor(QPalette::Text, fg);
    p.setColor(QPalette::WindowText, fg);
    p.setColor(QPalette::ButtonText, fg);
    p.setColor(QPalette::Button, bg2);
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, bg);
    p.setColor(QPalette::PlaceholderText, muted);
    p.setColor(QPalette::ToolTipBase, bg2);
    p.setColor(QPalette::ToolTipText, fg);
    p.setColor(QPalette::Disabled, QPalette::Text, muted);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, muted);
    return p;
}

QString Theme::styleSheet() const
{
    const QString hover = (dark ? bg2.lighter(130) : bg2.darker(110)).name();
    return QString(R"(
QMainWindow, QWidget#chrome { background: %1; }
QToolBar { background: %1; border: 0; padding: 4px 6px; spacing: 2px; }
QToolButton { background: transparent; border: 0; border-radius: 6px; padding: 5px; color: %3; }
QToolButton:hover { background: %6; }
QToolButton:pressed, QToolButton:checked { background: %2; }
QToolButton:disabled { color: %4; }
QToolButton::menu-indicator { image: none; width: 0; }
QLineEdit { background: %2; color: %3; border: 1px solid %2; border-radius: 8px; padding: 5px 10px;
            selection-background-color: %5; selection-color: %1; }
QLineEdit:focus { border: 1px solid %5; }
QMenu { background: %2; color: %3; border: 1px solid %6; padding: 4px; }
QMenu::item { padding: 6px 22px 6px 12px; border-radius: 4px; }
QMenu::item:selected { background: %5; color: %1; }
QMenu::item:disabled { color: %4; }
QMenu::separator { height: 1px; background: %6; margin: 4px 8px; }
QListView, QListWidget { background: %2; color: %3; border: 1px solid %6; outline: 0; }
QListView::item, QListWidget::item { padding: 5px 8px; }
QListView::item:selected, QListWidget::item:selected { background: %5; color: %1; }
QLabel { color: %3; }
QFrame#bar { background: %2; border-bottom: 1px solid %6; }
QStatusBar#status { background: %1; border-top: 1px solid %6; min-height: 20px; }
QStatusBar#status::item { border: 0; }
QLabel#statusText { color: %3; padding: 0 8px; }
QLabel#statusInfo { color: %4; padding: 0 8px; }
QDockWidget { color: %3; }
QDockWidget::title { background: %1; padding: 6px 10px; border-top: 1px solid %6; }
QWidget#chat { background: %1; }
QTextBrowser#chatLog { background: %1; color: %3; border: 0; selection-background-color: %5; selection-color: %1; }
QPlainTextEdit#chatInput { background: %2; color: %3; border: 1px solid %2; border-radius: 8px; padding: 4px 6px;
                           selection-background-color: %5; selection-color: %1; }
QPlainTextEdit#chatInput:focus { border: 1px solid %5; }
QPushButton { background: %6; color: %3; border: 0; border-radius: 6px; padding: 5px 12px; }
QPushButton:hover { background: %5; color: %1; }
QPushButton#primary { background: %5; color: %1; }
QProgressBar { background: transparent; border: 0; max-height: 2px; }
QProgressBar::chunk { background: %5; }
QScrollBar:vertical { background: %1; width: 10px; }
QScrollBar::handle:vertical { background: %6; border-radius: 4px; min-height: 24px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; }
QDialog { background: %1; }
)")
        .arg(bg.name(), bg2.name(), fg.name(), muted.name(), accent.name(), hover);
}
