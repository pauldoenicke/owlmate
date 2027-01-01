// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/live_container.h"

#include "update/app_version.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUrl>

namespace {

const auto kPackagePrefix = QStringLiteral("OwlMate-");
const auto kPackageEnd = QStringLiteral("-ios-unsigniert.ipa");
// Names of folders in Files that are longer are shortened, so that the place fits on a phone with large text.
constexpr qsizetype kLongestPart = 12;

bool isAbsolutePath(const QString &path)
{
    return !path.isEmpty() && QDir::isAbsolutePath(path);
}

// Also through links such as /var and /private/var on iOS
QString realPath(const QString &path)
{
    const QString canonical = QFileInfo(path).canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(path) : canonical;
}

} // namespace

LiveContainerMode liveContainerMode(const QString &lcHomePath, const QString &lpHomePath)
{
    if (!isAbsolutePath(lcHomePath))
        return LiveContainerMode::None;
    return isAbsolutePath(lpHomePath) ? LiveContainerMode::Multitask : LiveContainerMode::Normal;
}

QByteArray liveContainerInstallUrl(const QString &file)
{
    if (!isAbsolutePath(file) || !file.endsWith(QStringLiteral(".ipa"), Qt::CaseInsensitive) || QFileInfo(file).fileName().size() <= 4)
        return {};
    const QByteArray fileUrl = QUrl::fromLocalFile(QDir::cleanPath(file)).toEncoded();
    return QByteArrayLiteral("livecontainer://install?url=") + QUrl::toPercentEncoding(QString::fromLatin1(fileUrl));
}

QString liveContainerFilesPlace(const QString &folder, const QString &lcHomePath)
{
    if (!isAbsolutePath(folder) || !isAbsolutePath(lcHomePath))
        return {};
    const QString documents = realPath(lcHomePath + QStringLiteral("/Documents"));
    const QString path = realPath(folder);
    if (!path.startsWith(documents + u'/'))
        return {};
    QStringList parts{QStringLiteral("LiveContainer")};
    for (const QString &part : path.sliced(documents.size() + 1).split(u'/', Qt::SkipEmptyParts))
        parts.append(part.size() > kLongestPart ? part.first(8) + QStringLiteral("…") : part);
    return parts.join(QStringLiteral(" › "));
}

void removeInstalledPackages(const QString &folder, const QString &running)
{
    const QStringList names = QDir(folder).entryList({kPackagePrefix + u'*' + kPackageEnd}, QDir::Files);
    for (const QString &name : names) {
        const QString version = name.sliced(kPackagePrefix.size(), name.size() - kPackagePrefix.size() - kPackageEnd.size());
        if (!isNewerAppVersion(version, running))
            QFile::remove(QDir(folder).filePath(name));
    }
}
