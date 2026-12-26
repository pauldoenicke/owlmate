// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "update/app_installer.h"
#include "update/replace_and_restart.h"

#include <chrono>
#include <memory>

// Linux: the AppImage replaces its own file and starts the new one. Without an AppImage or without the right to write
// beside it, only the page of the release helps.
class AppImageInstaller : public AppInstaller
{
    Q_OBJECT

public:
    // appImage: the file that runs, as the AppImage tells in $APPIMAGE, empty outside of one
    AppImageInstaller(const QString &appImage, const QString &markerFolder, std::chrono::milliseconds startTimeout, QObject *parent = nullptr);

    InstallSupport support() const override;
    void install(const QString &file, const QByteArray &sha256) override;

    // Where the copy waits beside the old one
    static QString preparedPath(const QString &appImage);

private:
    const QString appImage_;
    const QString markerFolder_;
    const std::chrono::milliseconds startTimeout_;
    std::unique_ptr<ReplaceAndRestart> replacement_;
};
