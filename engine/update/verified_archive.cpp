// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/verified_archive.h"

#include "engine/uci/installed_engines.h"
#include "engine/update/archive.h"
#include "releases/file_checksum.h"

#include <QFile>

std::optional<UpdateError> unpackVerified(const QString &archive, const Release &release, const QString &folder,
                                          const UpdateSettings &settings, const std::atomic_bool &cancelled)
{
    QFile file(archive);
    if (!file.open(QIODevice::ReadOnly))
        return UpdateError{UpdateError::Code::CannotWrite, file.errorString()};
    const std::optional<QByteArray> sum = sha256Of(file, cancelled);
    if (!sum && !cancelled)
        return UpdateError{UpdateError::Code::CannotWrite, file.errorString()};
    if (release.sha256.isEmpty() || sum != release.sha256)
        return UpdateError{UpdateError::Code::WrongChecksum, QString::fromLatin1(sum.value_or(QByteArray()).toHex())};

    // The same open file, so nobody can exchange it in between.
    file.seek(0);
    const QString program = folder + u'/' + engineProgramName();
#ifdef Q_OS_WIN
    const QString suffix = QStringLiteral(".exe");
#else
    const QString suffix;
#endif
    const QList<WantedFile> files{
        {QStringLiteral("stockfish/") + settings.fileName + suffix, program},
        {QStringLiteral("stockfish/Copying.txt"), folder + u'/' + engineLicenseName()},
    };
    if (const std::optional<UpdateError> error =
            extractFiles(file, files, {settings.maxProgramBytes, settings.maxUnpackedBytes}, cancelled))
        return error;
    using enum QFileDevice::Permission;
    if (!QFile::setPermissions(program, ReadOwner | WriteOwner | ExeOwner | ReadGroup | ExeGroup | ReadOther | ExeOther))
        return UpdateError{UpdateError::Code::CannotWrite, program};
    return std::nullopt;
}
