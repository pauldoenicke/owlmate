// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/app_installer.h"
#include "update/app_update_settings.h"
#include "update/page_only.h"

#if defined(Q_OS_ANDROID)
#include "update/android_installer.h"
#elif defined(Q_OS_IOS)
#include "update/ios_url_opener.h"
#include "update/live_container_installer.h"
#include <QStandardPaths>
#elif defined(Q_OS_MACOS)
#include "update/mac_installer.h"

#include <QDesktopServices>
#include <QUrl>
#elif defined(Q_OS_WIN)
#include "update/installer_start.h"
#elif defined(Q_OS_LINUX)
#include "update/appimage_installer.h"

#include <QCoreApplication>
#endif

#include <chrono>

namespace {

[[maybe_unused]] constexpr std::chrono::seconds kStartTimeout{30};

} // namespace

AppInstaller *createAppInstaller(QObject *parent)
{
#if defined(Q_OS_ANDROID)
    return new AndroidInstaller(parent);
#elif defined(Q_OS_IOS)
    // Outside LiveContainer, only the page of the release helps, see live_container.h.
    return createIosInstaller(qEnvironmentVariable("LC_HOME_PATH"), qEnvironmentVariable("LP_HOME_PATH"),
                              QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation), runningAppVersion(), openIosUrl,
                              parent);
#elif defined(Q_OS_MACOS)
    MacInstaller::Tools tools;
    tools.open = [](const QString &file) { return QDesktopServices::openUrl(QUrl::fromLocalFile(file)); };
    return new MacInstaller(MacInstaller::runningBundle(), appUpdateFolder(), kStartTimeout, tools, parent);
#elif defined(Q_OS_WIN)
    return new InstallerStart({}, parent);
#elif defined(Q_OS_LINUX)
    return new AppImageInstaller(AppImageInstaller::runningAppImage(qEnvironmentVariable("APPIMAGE"), qEnvironmentVariable("APPDIR"),
                                                                    QCoreApplication::applicationFilePath()),
                                 appUpdateFolder(), kStartTimeout, parent);
#else
    return new PageOnly(ManualReason::NotPackaged, parent);
#endif
}
