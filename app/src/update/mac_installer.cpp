// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/mac_installer.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QTimer>
#include <QUuid>

namespace {

const auto kBundleName = QStringLiteral("OwlMate.app");

QString preparedPath(const QString &bundle)
{
    const QFileInfo info(bundle);
    return info.absolutePath() + QStringLiteral("/.") + info.fileName() + QStringLiteral(".new");
}

} // namespace

MacInstaller::MacInstaller(const QString &bundle, const QString &markerFolder, std::chrono::milliseconds startTimeout, Tools tools,
                           QObject *parent)
    : AppInstaller(parent), bundle_(bundle), markerFolder_(markerFolder), startTimeout_(startTimeout), tools_(std::move(tools))
{
}

MacInstaller::~MacInstaller()
{
    if (process_) {
        process_->disconnect(this);
        process_->kill();
        process_->waitForFinished(1000);
    }
}

QString MacInstaller::runningBundle()
{
    // Contents/MacOS/OwlMate
    const QString bundle = QDir::cleanPath(QCoreApplication::applicationDirPath() + QStringLiteral("/../.."));
    return bundle.endsWith(QStringLiteral(".app")) && QFileInfo(bundle).isDir() ? bundle : QString();
}

InstallSupport MacInstaller::support() const
{
    if (bundle_.isEmpty() || !QFileInfo(bundle_).isDir())
        return {InstallWay::Manual, ManualReason::NotPackaged};
    // Without the right to write, the user can still drag it with the Finder, which asks for a password.
    if (!QFileInfo(QFileInfo(bundle_).absolutePath()).isWritable())
        return {InstallWay::OpenPackage, ManualReason::NoWritePermission, bundle_};
    return {InstallWay::Replace, ManualReason::None, bundle_};
}

void MacInstaller::install(const QString &file, const QByteArray &sha256)
{
    file_ = file;
    // The file was checked when it was loaded. Neither hdiutil nor the Finder get it, if it has changed since.
    startChecked(file, sha256, [this] { attach(); });
}

void MacInstaller::attach()
{
    const QString file = file_;
    if (support().way != InstallWay::Replace) {
        openInstead();
        return;
    }
    mountPoint_ = markerFolder_ + QStringLiteral("/mount-") + QUuid::createUuid().toString(QUuid::Id128).first(12);
    if (!QDir().mkpath(mountPoint_)) {
        openInstead();
        return;
    }
    run(tools_.hdiutil, {QStringLiteral("attach"), QStringLiteral("-nobrowse"), QStringLiteral("-readonly"), QStringLiteral("-noautoopen"),
                         QStringLiteral("-mountpoint"), mountPoint_, file},
        [this](bool attached) {
            const QString source = mountPoint_ + u'/' + kBundleName;
            if (!attached || !QFileInfo(source).isDir()) {
                detach([this] { openInstead(); });
                return;
            }
            const QString prepared = preparedPath(bundle_);
            QDir(prepared).removeRecursively();
            // ditto keeps permissions, links and extended attributes, which the signature of the bundle needs.
            run(tools_.ditto, {source, prepared}, [this, prepared](bool copied) {
                detach([this, prepared, copied] {
                    if (!copied || !QFileInfo(prepared + QStringLiteral("/Contents/MacOS/OwlMate")).isExecutable()) {
                        QDir(prepared).removeRecursively();
                        openInstead();
                        return;
                    }
                    replacement_ = std::make_unique<ReplaceAndRestart>(ReplaceAndRestart::Plan{
                        bundle_, prepared, bundle_ + QStringLiteral("/Contents/MacOS/OwlMate"), markerFolder_,
                        QProcessEnvironment::systemEnvironment(), startTimeout_, [this] { return isLocked(); }});
                    connect(replacement_.get(), &ReplaceAndRestart::finished, this, [this, prepared](const std::optional<UpdateError> &error) {
                        QDir(prepared).removeRecursively();
                        if (error)
                            emit finished({InstallResult::Kind::Failed, *error});
                        else
                            emit finished({InstallResult::Kind::Quit});
                    });
                    replacement_->run();
                });
            });
        });
}

void MacInstaller::run(const QString &program, const QStringList &arguments, std::function<void(bool done)> next)
{
    process_ = std::make_unique<QProcess>();
    process_->setProgram(program);
    process_->setArguments(arguments);
    process_->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    process_->setStandardOutputFile(QProcess::nullDevice());
    auto *timer = new QTimer(process_.get());
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, process_.get(), &QProcess::kill);
    connect(process_.get(), &QProcess::finished, this, [this, next](int code, QProcess::ExitStatus status) {
        process_.release()->deleteLater();
        next(status == QProcess::NormalExit && code == 0);
    });
    connect(process_.get(), &QProcess::errorOccurred, this, [this, next](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return; // finished() follows.
        process_.release()->deleteLater();
        next(false);
    });
    timer->start(tools_.commandTimeout);
    process_->start();
}

void MacInstaller::detach(std::function<void()> next)
{
    run(tools_.hdiutil, {QStringLiteral("detach"), mountPoint_, QStringLiteral("-force")}, [this, next](bool) {
        QDir().rmdir(mountPoint_);
        next();
    });
}

void MacInstaller::openInstead()
{
    const bool opened = tools_.open && tools_.open(file_);
    emit finished(opened ? InstallResult{InstallResult::Kind::ManualSteps} : InstallResult{InstallResult::Kind::Failed, {UpdateError::Code::CannotWrite, file_}});
}
