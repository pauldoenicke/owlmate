// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "update/app_installer.h"

#include <QStringList>

// Installs nothing, but notes what it was given and answers as the test wants.
class FakeInstaller : public AppInstaller
{
    Q_OBJECT

public:
    explicit FakeInstaller(InstallSupport support = {InstallWay::Replace, ManualReason::None, QStringLiteral("/Programme/OwlMate.AppImage")})
        : support_(support)
    {
    }

    InstallSupport support() const override { return support_; }
    void install(const QString &file, const QByteArray &sha256) override
    {
        files.append(file);
        sums.append(sha256);
        if (answers)
            QMetaObject::invokeMethod(this, [this] { emit finished(result); }, Qt::QueuedConnection);
    }

    // What the real installers ask right before they replace anything
    bool lockedNow() const { return isLocked(); }

    InstallSupport support_;
    InstallResult result{InstallResult::Kind::Quit};
    bool answers = true; // otherwise the test emits finished() itself
    QStringList files;
    QList<QByteArray> sums;
};
