// SPDX-License-Identifier: GPL-3.0-or-later
#include "releases/github_release.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

std::optional<GitHubAsset> GitHubRelease::asset(const QString &name) const
{
    // The last one counts, as GitHub cannot have two of the same name anyway.
    std::optional<GitHubAsset> found;
    for (const GitHubAsset &file : assets) {
        if (file.name == name)
            found = file;
    }
    return found;
}

std::optional<QList<GitHubRelease>> readReleases(const QByteArray &json)
{
    const QJsonDocument document = QJsonDocument::fromJson(json);
    if (!document.isArray())
        return std::nullopt;
    QList<GitHubRelease> releases;
    for (const QJsonValue &value : document.array()) {
        if (!value.isObject())
            continue;
        const QJsonObject entry = value.toObject();
        GitHubRelease release{entry.value(u"tag_name").toString(), entry.value(u"draft").toBool(true),
                              entry.value(u"prerelease").toBool(true), entry.value(u"body").toString(), {}};
        for (const QJsonValue &file : entry.value(u"assets").toArray()) {
            release.assets.append({file[u"name"].toString(), qMax<qint64>(0, file[u"size"].toInteger()),
                                   sha256FromDigest(file[u"digest"].toString())});
        }
        releases.append(release);
    }
    return releases;
}

QByteArray sha256FromDigest(const QString &digest)
{
    const auto start = QStringLiteral("sha256:");
    const QByteArray sum = digest.startsWith(start) ? QByteArray::fromHex(digest.sliced(start.size()).toLatin1()) : QByteArray();
    // fromHex() skips whatever is not a digit.
    return sum.size() == 32 && digest.size() == start.size() + 64 ? sum : QByteArray();
}
