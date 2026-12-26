// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/installer_start.h"

#include <QFileInfo>
#include <QProcess>

InstallerStart::InstallerStart(QStringList arguments, QObject *parent) : AppInstaller(parent), arguments_(std::move(arguments))
{
}

void InstallerStart::install(const QString &file, const QByteArray &)
{
    // Detached, because it has to outlive the app.
    const bool started = QProcess::startDetached(file, arguments_, QFileInfo(file).absolutePath());
    QMetaObject::invokeMethod(this, [this, started, file] {
        emit finished(started ? InstallResult{InstallResult::Kind::Quit} : InstallResult{InstallResult::Kind::Failed, {UpdateError::Code::StartFailed, file}});
    }, Qt::QueuedConnection);
}
