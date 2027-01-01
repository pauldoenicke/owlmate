// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "update/app_installer.h"

// Android: hands the .apk to the installer of the system, which asks the user and needs the same signing key as
// before. The first time, Android wants the permission to install apps, see AppInstall.java.
class AndroidInstaller : public AppInstaller
{
    Q_OBJECT

public:
    using AppInstaller::AppInstaller;

    InstallSupport support() const override { return {InstallWay::System, ManualReason::None}; }
    void install(const QString &file, const QByteArray &sha256) override;
};
