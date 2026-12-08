#pragma once
#include <QString>
#include <QVariantList>
namespace AccentCatalog {
QVariantList entries(
    const QString &composeFile = "/usr/share/X11/locale/en_US.UTF-8/Compose");
QVariantList search(const QVariantList &entries, const QString &query);
bool contains(const QString &character);
} // namespace AccentCatalog
