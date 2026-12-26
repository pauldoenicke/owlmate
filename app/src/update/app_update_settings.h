// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "releases/github_servers.h"
#include "update/app_release.h"

#include <QByteArray>
#include <QStorageInfo>
#include <QString>

#include <chrono>
#include <functional>

// The key that releases are signed with, from packaging/release-signing-key.pub. Empty if the app was built without
// one, then it installs nothing.
QByteArray compiledSigningKey();
// The version of this build
QString runningAppVersion();
// Where downloads wait for their installation
QString appUpdateFolder();

// Where new versions of the app come from and what they may use. The tests replace it.
struct AppUpdateSettings {
    GitHubServers servers;
    QString repository = kAppRepository;
    QString running = runningAppVersion();
    QString fileEnd = appFileEnd();
    QByteArray publicKey = compiledSigningKey();
    QString folder = appUpdateFolder();

    std::chrono::milliseconds timeout{30'000}; // without any progress
    qint64 maxListBytes = 4 * 1024 * 1024;
    qint64 maxChecksumBytes = 64 * 1024;
    qint64 maxSignatureBytes = 1024;
    // Several times as much as a package needs today
    qint64 maxFileBytes = 600'000'000;

    std::function<qint64(const QString &folder)> freeBytes = [](const QString &folder) {
        return QStorageInfo(folder).bytesAvailable();
    };
};
