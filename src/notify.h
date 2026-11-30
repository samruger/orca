#pragma once
#include <QString>

// A desktop notification through the freedesktop service. If none answers, nothing happens.
namespace Notify {
void send(const QString &title, const QString &body, const QString &icon = "orca");
}
