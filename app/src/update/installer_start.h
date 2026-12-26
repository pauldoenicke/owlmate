// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "update/app_installer.h"

#include <QStringList>

// Windows: starts the downloaded installation program, which replaces the app and starts it again. The app ends
// right away, so that its files are free.
class InstallerStart : public AppInstaller
{
    Q_OBJECT

public:
    explicit InstallerStart(QStringList arguments = {}, QObject *parent = nullptr);

    InstallSupport support() const override { return {InstallWay::Installer, ManualReason::None}; }
    void install(const QString &file, const QByteArray &sha256) override;

private:
    const QStringList arguments_;
};

// Phones without a way to install, and every other system: only the page of the release
class PageOnly : public AppInstaller
{
    Q_OBJECT

public:
    explicit PageOnly(ManualReason reason, QObject *parent = nullptr) : AppInstaller(parent), reason_(reason) {}

    InstallSupport support() const override { return {InstallWay::Manual, reason_}; }
    void install(const QString &, const QByteArray &) override
    {
        QMetaObject::invokeMethod(this, [this] { emit finished({InstallResult::Kind::Failed, {UpdateError::Code::NoFile}}); },
                                  Qt::QueuedConnection);
    }

private:
    const ManualReason reason_;
};
