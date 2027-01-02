// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QCryptographicHash>
#include <QDeadlineTimer>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QString>
#include <QTest>

#include <chrono>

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

// Whether every process that runs a file of the folder has ended, within ten seconds. The system may end a version
// before it has run a single command, so this looks at the command lines of all processes. Only the processes of a
// test can have its temporary folder in them.
inline bool noneRunsFrom(const QString &folder)
{
    // Also as /private/var, where /var leads on macOS
    const QByteArray path = folder.toUtf8();
    const QByteArray real = QFileInfo(folder).canonicalFilePath().toUtf8();
    QDeadlineTimer deadline(std::chrono::seconds(10));
    while (true) {
        QProcess ps;
        ps.start(QStringLiteral("ps"), {"-A", "-ww", "-o", "args="});
        if (ps.waitForFinished(5000) && ps.exitCode() == 0) {
            const QByteArray all = ps.readAllStandardOutput();
            if (!all.contains(path) && (real.isEmpty() || !all.contains(real)))
                return true;
        }
        if (deadline.hasExpired())
            return false;
        QTest::qWait(20);
    }
}

} // namespace FakePrograms
