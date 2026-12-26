// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/replace_and_restart.h"

#include "update/update_start.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QUuid>

#include <chrono>

#if defined(Q_OS_UNIX)
#include <csignal>
#endif
#if defined(Q_OS_MACOS)
#include <libproc.h>
#endif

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

// Whether the process is still the one that was started, and not another one that got its number later
[[maybe_unused]] bool isStartedVersion(qint64 pid, const QString &program, const QString &marker)
{
#if defined(Q_OS_LINUX)
    Q_UNUSED(program)
    // Only this start has the marker in its environment.
    QFile environment(QStringLiteral("/proc/%1/environ").arg(pid));
    if (!environment.open(QIODevice::ReadOnly))
        return false;
    const QByteArray entry = QByteArray(kUpdateStartVariable) + '=' + marker.toUtf8();
    return environment.readAll().split('\0').contains(entry);
#elif defined(Q_OS_MACOS)
    Q_UNUSED(marker)
    char path[PROC_PIDPATHINFO_MAXSIZE];
    const int length = proc_pidpath(static_cast<int>(pid), path, sizeof(path));
    return length > 0 && QFileInfo(QString::fromUtf8(path, length)).canonicalFilePath() == QFileInfo(program).canonicalFilePath();
#else
    Q_UNUSED(pid)
    Q_UNUSED(program)
    Q_UNUSED(marker)
    return false;
#endif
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
    if (isLocked()) {
        QMetaObject::invokeMethod(this, [this] { emit finished(UpdateError{Locked, plan_.target}); }, Qt::QueuedConnection);
        return;
    }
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
    if (!process.startDetached(&pid_)) {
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
        pid_ = 0;
        // If a game or a presentation has just begun, this version goes on and may still need its files, as an
        // OwlMate.app does. The next installation removes what is left.
        const bool staying = isLocked();
        QFile::remove(marker_);
        if (!staying)
            removeEntry(oldPath(plan_.target));
        emit finished(std::nullopt);
    } else if (isLocked()) {
        // A game against a friend or a presentation has begun in the meantime. It goes on in this version.
        poll_.stop();
        rollBack({UpdateError::Code::Locked, QStringLiteral("Locked while the new version started")});
    } else if (deadline_.hasExpired()) {
        poll_.stop();
        rollBack({UpdateError::Code::StartFailed, QStringLiteral("No answer from the new version")});
    }
}

void ReplaceAndRestart::rollBack(const UpdateError &error)
{
    const QString old = oldPath(plan_.target);
    // A new version that only answers later must not run beside the old one. Only exactly the process that was
    // started is ended, never one by its name.
#if defined(Q_OS_UNIX)
    if (pid_ > 0 && isStartedVersion(pid_, plan_.program, marker_))
        ::kill(static_cast<pid_t>(pid_), SIGTERM);
#endif
    pid_ = 0;
    // If it starts anyway, it finds no marker to answer.
    if (!marker_.isEmpty())
        QFile::remove(marker_);
    if (!removeEntry(plan_.target) || !QDir().rename(old, plan_.target)) {
        emit finished(UpdateError{UpdateError::Code::CannotWrite, QStringLiteral("The old version could not be put back: %1").arg(old)});
        return;
    }
    emit finished(error);
}
