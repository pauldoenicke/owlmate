// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/copied_package.h"

#include "releases/file_checksum.h"

#include <QFile>
#include <QThread>

#include <atomic>
#include <memory>

void copyChecked(const QString &from, const QString &to, const QByteArray &sha256, QObject *context,
                 std::function<void(const std::optional<UpdateError> &error)> callback)
{
    auto result = std::make_shared<std::optional<UpdateError>>();
    QThread *thread = QThread::create([from, to, sha256, result] {
        using enum UpdateError::Code;
        QFile::remove(to);
        if (!QFile::copy(from, to)) {
            *result = UpdateError{CannotWrite, to};
            return;
        }
        QFile copy(to);
        const std::atomic_bool never = false;
        const std::optional<QByteArray> sum = copy.open(QIODevice::ReadOnly) ? sha256Of(copy, never) : std::nullopt;
        copy.close();
        if (sum != sha256) {
            QFile::remove(to);
            *result = sum ? UpdateError{WrongChecksum, to} : UpdateError{CannotWrite, to};
            return;
        }
        using enum QFileDevice::Permission;
        if (!QFile::setPermissions(to, ReadOwner | WriteOwner | ExeOwner | ReadGroup | ExeGroup | ReadOther | ExeOther)) {
            QFile::remove(to);
            *result = UpdateError{CannotWrite, to};
        }
    });
    QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    QObject::connect(thread, &QThread::finished, context, [result, callback] { callback(*result); });
    thread->start();
}

void checkPackage(const QString &file, const QByteArray &sha256, QObject *context,
                  std::function<void(const std::optional<UpdateError> &error)> callback)
{
    auto result = std::make_shared<std::optional<UpdateError>>();
    QThread *thread = QThread::create([file, sha256, result] {
        using enum UpdateError::Code;
        QFile package(file);
        const std::atomic_bool never = false;
        const std::optional<QByteArray> sum = package.open(QIODevice::ReadOnly) ? sha256Of(package, never) : std::nullopt;
        if (!sum)
            *result = UpdateError{CannotWrite, file};
        else if (sha256.isEmpty() || *sum != sha256)
            *result = UpdateError{WrongChecksum, file};
    });
    QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    QObject::connect(thread, &QThread::finished, context, [result, callback] { callback(*result); });
    thread->start();
}
