// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "update/app_installer.h"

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
