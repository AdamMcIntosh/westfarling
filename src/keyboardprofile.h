#pragma once
#include "workspaceprofiles.h"
namespace KeyboardProfile {
QString validate(const QVariantMap &settings);
QString lua(const QVariantMap &settings);
QByteArray merge(const QByteArray &original, const QVariantMap &settings,
                 QString &error);
QVariantMap inspect(const WorkspaceProfiles::Runner &,
                    const std::shared_ptr<std::atomic_bool> &);
QString compile(const QVariantMap &, const WorkspaceProfiles::Runner &,
                const std::shared_ptr<std::atomic_bool> &);
QStringList keys();
} // namespace KeyboardProfile
