// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "update/app_installer.h"
#include "update/replace_and_restart.h"

#include <chrono>
#include <functional>
#include <memory>

// Linux: the AppImage replaces its own file and starts the new one. Without an AppImage or without the right to write
// beside it, only the page of the release helps.
class AppImageInstaller : public AppInstaller
{
    Q_OBJECT

public:
    // Bytes that may still be written in a folder
    using FreeBytes = std::function<qint64(const QString &folder)>;

    // appImage: the file that runs, see runningAppImage()
    AppImageInstaller(const QString &appImage, const QString &markerFolder, std::chrono::milliseconds startTimeout, QObject *parent = nullptr,
                      FreeBytes freeBytes = {});

    InstallSupport support() const override;
    void install(const QString &file, const QByteArray &sha256) override;

    // Where the copy waits beside the old one
    static QString preparedPath(const QString &appImage);
    // The AppImage of this program, from the variables that its runtime sets. Programs that another AppImage starts
    // inherit them, so they only count if this program runs from the mounted AppImage. Empty otherwise
    static QString runningAppImage(const QString &appImage, const QString &appDir, const QString &program);

private:
    const QString appImage_;
    const QString markerFolder_;
    const std::chrono::milliseconds startTimeout_;
    const FreeBytes freeBytes_;
    std::unique_ptr<ReplaceAndRestart> replacement_;
};
