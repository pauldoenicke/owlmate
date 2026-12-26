// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "releases/github_release.h"

#include <QString>
#include <QUrl>

#include <optional>

// A release of the app that is newer than the running one, with what belongs to it
struct AppRelease {
    QString version; // "0.2.0"
    QString tag; // "v0.2.0"
    QString notes;
    std::optional<GitHubAsset> file = {}; // for this system, empty if there is none
    std::optional<GitHubAsset> checksums = {}; // SHA256SUMS
    std::optional<GitHubAsset> signature = {}; // SHA256SUMS.sig, made by the maintainer

    bool operator==(const AppRelease &) const = default;
};

// The repository of the app
inline const QString kAppRepository = QStringLiteral("pauldoenicke/owlmate");
inline const QString kChecksumsName = QStringLiteral("SHA256SUMS");
inline const QString kSignatureName = QStringLiteral("SHA256SUMS.sig");

// The kind of package that this system installs, as the end of the file name, for example "linux-x86_64.AppImage".
// Empty where there is none, for example on Linux with ARM.
QString appFileEnd();
// Name of the file of a version, as release.yml publishes it
QString appFileName(const QString &version, const QString &end);

// The newest final release that is strictly newer than the running version. Drafts, previews and tags of another form
// do not count. Empty if there is none. signedOnly: also releases without a signature do not count, because a
// release is published before the maintainer signs it, and an app with a key could not install it until then.
std::optional<AppRelease> newestAppRelease(const QList<GitHubRelease> &releases, const QString &running, const QString &fileEnd,
                                           bool signedOnly = false);

// Page of a release on GitHub
QUrl appReleasePage(const QString &tag);
