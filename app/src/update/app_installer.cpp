// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/app_installer.h"
#include "update/copied_package.h"

void AppInstaller::startChecked(const QString &file, const QByteArray &sha256, std::function<void()> start)
{
    checkPackage(file, sha256, this, [this, file, start = std::move(start)](const std::optional<UpdateError> &error) {
        if (error)
            emit finished({InstallResult::Kind::Failed, *error});
        else if (isLocked())
            emit finished({InstallResult::Kind::Failed, {UpdateError::Code::Locked, file}});
        else
            start();
    });
}

void AppInstaller::openInstallerApp()
{
    QMetaObject::invokeMethod(this, [this] { emit finished({InstallResult::Kind::Failed, {UpdateError::Code::NoFile}}); },
                              Qt::QueuedConnection);
}
