#pragma once
#include <QString>
#include <QUrl>

// What the address bar does with what was typed: a URL as typed, a host made into one, or a search.
namespace Input {
QUrl resolve(const QString &text, const QString &searchTemplate);
}
