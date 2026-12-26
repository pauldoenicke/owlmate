// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QUrl>

#include <optional>

// A file of a release on GitHub
struct GitHubAsset {
    QString name;
    qint64 size = 0; // in bytes, never negative
    QByteArray sha256 = {}; // from the field digest, empty if GitHub does not tell it

    bool operator==(const GitHubAsset &) const = default;
};

// One entry of the list of releases of a repository. Whoever does not say clearly that it is final counts as a
// draft or a preview.
struct GitHubRelease {
    QString tag;
    bool draft = true;
    bool prerelease = true;
    QString notes; // the text of the release, as written there
    QList<GitHubAsset> assets;

    bool isFinal() const { return !draft && !prerelease; }
    // Empty if there is no such file
    std::optional<GitHubAsset> asset(const QString &name) const;
};

// The entries of the answer of /repos/{owner}/{repo}/releases. Entries that are no objects are skipped. Empty if the
// text is not a list.
std::optional<QList<GitHubRelease>> readReleases(const QByteArray &json);

// The checksum in a field digest such as "sha256:<64 hexadecimal digits>", empty for anything else
QByteArray sha256FromDigest(const QString &digest);
