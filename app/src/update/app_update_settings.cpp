// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/app_update_settings.h"

#include <QFile>
#include <QStandardPaths>

QByteArray compiledSigningKey()
{
    // Only there if packaging/release-signing-key.pub existed when the app was built.
    QFile key(QStringLiteral(":/release/signing-key.pem"));
    return key.open(QIODevice::ReadOnly) ? key.read(4096) : QByteArray();
}

QString appUpdateFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/app-update");
}

QString runningAppVersion()
{
    return QStringLiteral(APP_VERSION);
}
