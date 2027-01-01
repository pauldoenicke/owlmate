// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/live_container_installer.h"

#include "update/copied_package.h"
#include "update/installer_start.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>

LiveContainerInstaller::LiveContainerInstaller(const Setup &setup, Opener opener, QObject *parent)
    : AppInstaller(parent), setup_(setup), opener_(std::move(opener))
{
    if (!setup_.documents.isEmpty())
        removeInstalledPackages(setup_.documents, setup_.running);
}

InstallSupport LiveContainerInstaller::support() const
{
    if (setup_.mode == LiveContainerMode::Multitask)
        return {InstallWay::LiveContainer, ManualReason::None};
    const QString place = liveContainerFilesPlace(setup_.documents, setup_.lcHomePath);
    if (place.isEmpty())
        return {InstallWay::Manual, ManualReason::SharedInLiveContainer};
    return {InstallWay::LiveContainerFiles, ManualReason::None, place};
}

void LiveContainerInstaller::install(const QString &file, const QByteArray &sha256)
{
    if (support().way == InstallWay::LiveContainer) {
        // The file stays in app-update/ under HOME/Library. In LiveProcess, HOME is the container of OwlMate inside
        // LiveContainer or its app group (LCBootstrap.m:283), both of which LiveContainer itself reads.
        startChecked(file, sha256, [this, file] { open(liveContainerInstallUrl(file), file, InstallResult::Kind::HandedOver); });
        return;
    }
    if (support().way != InstallWay::LiveContainerFiles) {
        finish({InstallResult::Kind::Failed, {UpdateError::Code::NoFile}});
        return;
    }
    startChecked(file, sha256, [this, file, sha256] {
        const QString target = QDir(setup_.documents).filePath(QFileInfo(file).fileName());
        if (!QDir().mkpath(setup_.documents)) {
            finish({InstallResult::Kind::Failed, {UpdateError::Code::CannotWrite, setup_.documents}});
            return;
        }
        // The copy is checked once more, because from now on it is what the user installs.
        copyChecked(file, target, sha256, this, [this, target, sha256](const std::optional<UpdateError> &error) {
            if (error) {
                finish({InstallResult::Kind::Failed, *error});
                return;
            }
            prepared_ = target;
            sha256_ = sha256;
            // As in openInstallerApp(): a game that has just begun keeps the checked copy for later, and the user can
            // discard it.
            finish(isLocked() ? InstallResult{InstallResult::Kind::Failed, {UpdateError::Code::Locked, target}}
                              : InstallResult{InstallResult::Kind::ManualSteps});
        });
    });
}

void LiveContainerInstaller::openInstallerApp()
{
    if (prepared_.isEmpty()) {
        AppInstaller::openInstallerApp();
        return;
    }
    // Right before the user sees the file in LiveContainer. A file that has changed is deleted, so that it is never
    // installed.
    const QString file = prepared_;
    checkPackage(file, sha256_, this, [this, file](const std::optional<UpdateError> &error) {
        if (error) {
            QFile::remove(file);
            prepared_.clear();
            finish({InstallResult::Kind::Failed, *error});
        } else if (isLocked()) {
            finish({InstallResult::Kind::Failed, {UpdateError::Code::Locked, file}});
        } else {
            open(QByteArray(kLiveContainerListUrl), file, InstallResult::Kind::HandedOver);
        }
    });
}

void LiveContainerInstaller::discardCopies()
{
    if (!prepared_.isEmpty())
        QFile::remove(prepared_);
    prepared_.clear();
    sha256_.clear();
}

void LiveContainerInstaller::open(const QByteArray &url, const QString &file, InstallResult::Kind success)
{
    if (url.isEmpty() || !opener_) {
        finish({InstallResult::Kind::Failed, {UpdateError::Code::StartFailed, file}});
        return;
    }
    QPointer<LiveContainerInstaller> self(this);
    opener_(url, [self, file, success](bool opened) {
        if (self)
            self->finish(opened ? InstallResult{success} : InstallResult{InstallResult::Kind::Failed, {UpdateError::Code::StartFailed, file}});
    });
}

void LiveContainerInstaller::finish(const InstallResult &result)
{
    // Always after returning, also if the opener answers at once
    QMetaObject::invokeMethod(this, [this, result] { emit finished(result); }, Qt::QueuedConnection);
}

AppInstaller *createIosInstaller(const QString &lcHomePath, const QString &lpHomePath, const QString &documents,
                                 const QString &running, LiveContainerInstaller::Opener opener, QObject *parent)
{
    const LiveContainerMode mode = liveContainerMode(lcHomePath, lpHomePath);
    if (mode == LiveContainerMode::None)
        return new PageOnly(ManualReason::NotPossible, parent);
    return new LiveContainerInstaller({mode, lcHomePath, documents, running}, std::move(opener), parent);
}
