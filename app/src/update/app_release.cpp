// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/app_release.h"

#include "update/app_version.h"

QString appFileEnd()
{
#if defined(Q_OS_ANDROID)
#if defined(Q_PROCESSOR_ARM_64)
    return QStringLiteral("android-arm64.apk");
#else
    return {};
#endif
#elif defined(Q_OS_IOS)
    return QStringLiteral("ios-unsigniert.ipa");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macos-universal.dmg");
#elif defined(Q_OS_WIN) && defined(Q_PROCESSOR_X86_64)
    return QStringLiteral("windows-x64.exe");
#elif defined(Q_OS_LINUX) && defined(Q_PROCESSOR_X86_64)
    return QStringLiteral("linux-x86_64.AppImage");
#else
    return {};
#endif
}

QString appFileName(const QString &version, const QString &end)
{
    return QStringLiteral("OwlMate-%1-%2").arg(version, end);
}

std::optional<AppRelease> newestAppRelease(const QList<GitHubRelease> &releases, const QString &running, const QString &fileEnd,
                                           bool signedOnly)
{
    std::optional<AppRelease> newest;
    for (const GitHubRelease &release : releases) {
        const QString version = release.tag.startsWith(u'v') ? release.tag.sliced(1) : QString();
        if (!release.isFinal() || !isNewerAppVersion(version, running) || (newest && !isNewerAppVersion(version, newest->version)))
            continue;
        if (signedOnly && (!release.asset(kChecksumsName) || !release.asset(kSignatureName)))
            continue;
        newest = AppRelease{version, release.tag, release.notes};
        if (!fileEnd.isEmpty())
            newest->file = release.asset(appFileName(version, fileEnd));
        newest->checksums = release.asset(kChecksumsName);
        newest->signature = release.asset(kSignatureName);
    }
    return newest;
}

QUrl appReleasePage(const QString &tag)
{
    QUrl url(QStringLiteral("https://github.com/%1/releases").arg(kAppRepository));
    // The tag has the form of a version, so it needs no escaping, but an unknown one leads to the list.
    if (!tag.isEmpty() && isAppVersion(tag.sliced(tag.startsWith(u'v') ? 1 : 0)))
        url.setPath(url.path() + QStringLiteral("/tag/") + tag);
    return url;
}
