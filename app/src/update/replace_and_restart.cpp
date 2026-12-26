// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/replace_and_restart.h"

#include "update/update_start.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QUuid>

#include <chrono>

using namespace std::chrono_literals;

namespace {

constexpr auto kPollInterval = 100ms;

// Files and folders alike, without following links
bool removeEntry(const QString &path)
{
    const QFileInfo info(path);
    if (info.isDir() && !info.isSymLink())
        return QDir(path).removeRecursively();
    return !info.exists() && !info.isSymLink() ? true : QFile::remove(path);
}

} // namespace

ReplaceAndRestart::ReplaceAndRestart(const Plan &plan, QObject *parent) : QObject(parent), plan_(plan)
{
    poll_.setInterval(kPollInterval);
    connect(&poll_, &QTimer::timeout, this, &ReplaceAndRestart::look);
}

QString ReplaceAndRestart::oldPath(const QString &target)
{
    const QFileInfo info(target);
    return info.absolutePath() + QStringLiteral("/.") + info.fileName() + QStringLiteral(".old");
}

void ReplaceAndRestart::run()
{
    const QString old = oldPath(plan_.target);
    using enum UpdateError::Code;
    // Left over from an earlier attempt that was interrupted
    removeEntry(old);
    if (!QDir().rename(plan_.target, old)) {
        QMetaObject::invokeMethod(this, [this] { emit finished(UpdateError{CannotWrite, plan_.target}); }, Qt::QueuedConnection);
        return;
    }
    if (!QDir().rename(plan_.prepared, plan_.target)) {
        QDir().rename(old, plan_.target);
        QMetaObject::invokeMethod(this, [this] { emit finished(UpdateError{CannotWrite, plan_.target}); }, Qt::QueuedConnection);
        return;
    }
    if (!QDir().mkpath(plan_.markerFolder)) {
        QMetaObject::invokeMethod(this, [this] { rollBack({CannotWrite, plan_.markerFolder}); }, Qt::QueuedConnection);
        return;
    }
    marker_ = plan_.markerFolder + QStringLiteral("/started-") + QUuid::createUuid().toString(QUuid::Id128);
    QProcess process;
    process.setProgram(plan_.program);
    QProcessEnvironment environment = plan_.environment;
    environment.insert(QString::fromLatin1(kUpdateStartVariable), marker_);
    process.setProcessEnvironment(environment);
    process.setWorkingDirectory(QFileInfo(plan_.target).absolutePath());
    // Detached, because the new version has to outlive this one.
    if (!process.startDetached()) {
        QMetaObject::invokeMethod(this, [this] { rollBack({StartFailed, plan_.program}); }, Qt::QueuedConnection);
        return;
    }
    deadline_ = QDeadlineTimer(plan_.startTimeout);
    poll_.start();
}

void ReplaceAndRestart::look()
{
    if (QFileInfo::exists(marker_)) {
        poll_.stop();
        QFile::remove(marker_);
        removeEntry(oldPath(plan_.target));
        emit finished(std::nullopt);
    } else if (deadline_.hasExpired()) {
        poll_.stop();
        rollBack({UpdateError::Code::StartFailed, QStringLiteral("No answer from the new version")});
    }
}

void ReplaceAndRestart::rollBack(const UpdateError &error)
{
    const QString old = oldPath(plan_.target);
    // A new version that only starts later finds no marker to answer. It may still be running from its file, which
    // the system keeps until it ends.
    if (!marker_.isEmpty())
        QFile::remove(marker_);
    if (!removeEntry(plan_.target) || !QDir().rename(old, plan_.target)) {
        emit finished(UpdateError{UpdateError::Code::CannotWrite, QStringLiteral("The old version could not be put back: %1").arg(old)});
        return;
    }
    emit finished(error);
}
