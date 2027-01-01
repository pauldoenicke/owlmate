// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/appimage_installer.h"

#include "update/copied_package.h"

#include <QDir>
#include <QFileInfo>
#include <QStorageInfo>

namespace {

// What the runtime of the running AppImage has set. The new one sets its own.
QProcessEnvironment environmentForNewVersion()
{
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString mounted = environment.value(QStringLiteral("APPDIR"));
    for (const char *name : {"APPIMAGE", "APPDIR", "ARGV0", "OWD"})
        environment.remove(QString::fromLatin1(name));
    if (!mounted.isEmpty()) {
        for (const char *name : {"LD_LIBRARY_PATH", "QT_PLUGIN_PATH", "QML_IMPORT_PATH", "QML2_IMPORT_PATH", "PATH", "XDG_DATA_DIRS"}) {
            QStringList parts = environment.value(QString::fromLatin1(name)).split(u':', Qt::SkipEmptyParts);
            parts.removeIf([&mounted](const QString &part) { return part.startsWith(mounted); });
            if (parts.isEmpty())
                environment.remove(QString::fromLatin1(name));
            else
                environment.insert(QString::fromLatin1(name), parts.join(u':'));
        }
    }
    return environment;
}

} // namespace

AppImageInstaller::AppImageInstaller(const QString &appImage, const QString &markerFolder, std::chrono::milliseconds startTimeout, QObject *parent,
                                     FreeBytes freeBytes)
    : AppInstaller(parent), appImage_(appImage), markerFolder_(markerFolder), startTimeout_(startTimeout),
      freeBytes_(freeBytes ? std::move(freeBytes) : FreeBytes([](const QString &folder) { return QStorageInfo(folder).bytesAvailable(); }))
{
}

QString AppImageInstaller::runningAppImage(const QString &appImage, const QString &appDir, const QString &program)
{
    if (appImage.isEmpty() || appDir.isEmpty() || program.isEmpty())
        return {};
    // Also through links, in either of them
    const QString mounted = QFileInfo(appDir).canonicalFilePath();
    const QString running = QFileInfo(program).canonicalFilePath();
    return !mounted.isEmpty() && !running.isEmpty() && running.startsWith(mounted + u'/') ? appImage : QString();
}

InstallSupport AppImageInstaller::support() const
{
    const QFileInfo file(appImage_);
    if (appImage_.isEmpty() || !file.isFile())
        return {InstallWay::Manual, ManualReason::NotPackaged};
    // Both renames happen in the folder.
    if (!QFileInfo(file.absolutePath()).isWritable() || !file.isWritable())
        return {InstallWay::Manual, ManualReason::NoWritePermission, file.absoluteFilePath()};
    return {InstallWay::Replace, ManualReason::None, file.absoluteFilePath()};
}

QString AppImageInstaller::preparedPath(const QString &appImage)
{
    const QFileInfo info(appImage);
    return info.absolutePath() + QStringLiteral("/.") + info.fileName() + QStringLiteral(".new");
}

void AppImageInstaller::install(const QString &file, const QByteArray &sha256)
{
    if (support().way != InstallWay::Replace) {
        QMetaObject::invokeMethod(this, [this] { emit finished({InstallResult::Kind::Failed, {UpdateError::Code::CannotWrite, appImage_}}); },
                                  Qt::QueuedConnection);
        return;
    }
    const QString target = QFileInfo(appImage_).absoluteFilePath();
    const QString prepared = preparedPath(target);
    // The copy goes beside the old one, which may be on another disk than the download.
    const qint64 needed = QFileInfo(file).size();
    const qint64 free = freeBytes_(QFileInfo(target).absolutePath());
    // Below zero the system does not tell, and copyChecked() still reports a full disk.
    if (free >= 0 && free < needed) {
        QMetaObject::invokeMethod(this, [this, needed] {
            emit finished({InstallResult::Kind::Failed, {UpdateError::Code::NoSpace, QStringLiteral("%1 bytes needed beside the AppImage").arg(needed)}});
        }, Qt::QueuedConnection);
        return;
    }
    copyChecked(file, prepared, sha256, this, [this, target, prepared](const std::optional<UpdateError> &error) {
        if (error) {
            emit finished({InstallResult::Kind::Failed, *error});
            return;
        }
        replacement_ = std::make_unique<ReplaceAndRestart>(ReplaceAndRestart::Plan{
            target, prepared, target, markerFolder_, environmentForNewVersion(), startTimeout_, [this] { return isLocked(); }});
        connect(replacement_.get(), &ReplaceAndRestart::finished, this, [this, prepared](const std::optional<UpdateError> &error) {
            QFile::remove(prepared);
            if (error)
                emit finished({InstallResult::Kind::Failed, *error});
            else
                emit finished({InstallResult::Kind::Quit});
        });
        replacement_->run();
    });
}
