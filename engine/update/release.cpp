// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/release.h"

#include "engine/uci/installed_engines.h"
#include "releases/github_release.h"

#include <QVersionNumber>

namespace {

const auto kProject = QStringLiteral("https://github.com/official-stockfish/Stockfish");
const auto kTagStart = QStringLiteral("sf_");

} // namespace

QString releaseFileName()
{
#if defined(Q_OS_MACOS)
    return QStringLiteral("stockfish-macos-universal");
#else
#if defined(Q_OS_WIN)
    const QString system = QStringLiteral("windows");
#else
    const QString system = QStringLiteral("linux");
#endif
#if defined(Q_PROCESSOR_ARM_64)
    const QString processor = QStringLiteral("arm64");
#else
    const QString processor = QStringLiteral("x86-64");
#endif
    return QStringLiteral("stockfish-%1-%2-universal").arg(system, processor);
#endif
}

QString releaseFileExtension()
{
#ifdef Q_OS_WIN
    return QStringLiteral(".zip");
#else
    return QStringLiteral(".tar.gz");
#endif
}

std::optional<Release> newestRelease(const QByteArray &json, const QString &file)
{
    const std::optional<QList<GitHubRelease>> releases = readReleases(json);
    if (!releases)
        return std::nullopt;
    std::optional<Release> newest;
    for (const GitHubRelease &entry : *releases) {
        const QString version = entry.tag.startsWith(kTagStart) ? entry.tag.sliced(kTagStart.size()) : QString();
        if (!isEngineVersion(version) || !entry.isFinal())
            continue;
        if (newest && !isNewer(version, newest->version))
            continue;
        newest = Release{version};
        if (const std::optional<GitHubAsset> asset = entry.asset(file)) {
            newest->size = asset->size;
            newest->sha256 = asset->sha256;
        }
    }
    return newest;
}

bool isNewer(const QString &version, const QString &than)
{
    return QVersionNumber::fromString(version) > QVersionNumber::fromString(than);
}

QUrl releaseNotes(const QString &version)
{
    return QUrl(kProject + QStringLiteral("/releases/tag/") + kTagStart + version);
}

QUrl releaseSource(const QString &version)
{
    return QUrl(kProject + QStringLiteral("/tree/") + kTagStart + version);
}

QUrl releaseLicense(const QString &version)
{
    return QUrl(kProject + QStringLiteral("/blob/") + kTagStart + version + QStringLiteral("/Copying.txt"));
}
