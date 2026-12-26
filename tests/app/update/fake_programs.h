// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QFile>
#include <QString>

// Shell scripts in place of versions of the app and of programs of the system
namespace FakePrograms {

// A version that answers like confirmUpdatedStart() and notes where it ran and with which variables
inline QByteArray startingVersion(const QString &log)
{
    return "#!/bin/sh\n"
           "echo \"$(pwd) APPIMAGE=${APPIMAGE:-none} APPDIR=${APPDIR:-none} PATH=$PATH\" > '" + log.toUtf8() + "'\n"
           "[ -n \"$OWLMATE_UPDATE_STARTED\" ] && echo started > \"$OWLMATE_UPDATE_STARTED\"\n"
           "exit 0\n";
}

// A version that never shows a window
inline QByteArray brokenVersion()
{
    return "#!/bin/sh\nexit 1\n";
}

inline bool write(const QString &path, const QByteArray &content, bool executable = true)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(content) != content.size())
        return false;
    file.close();
    return !executable || file.setPermissions(file.permissions() | QFile::ExeOwner);
}

inline QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

inline QByteArray sha256(const QByteArray &content)
{
    return QCryptographicHash::hash(content, QCryptographicHash::Sha256);
}

} // namespace FakePrograms
