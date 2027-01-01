// SPDX-License-Identifier: GPL-3.0-or-later
#include "fake_programs.h"
#include "update/installer_start.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

// Windows starts the downloaded installation program. Here a shell script takes its place.
class TestInstallerStart : public QObject
{
    Q_OBJECT

private slots:
    void startsTheCheckedProgram();
    void refusesAChangedProgram();

private:
    InstallResult install(InstallerStart &installer, const QString &file, const QByteArray &sha256);
};

InstallResult TestInstallerStart::install(InstallerStart &installer, const QString &file, const QByteArray &sha256)
{
    QSignalSpy finished(&installer, &AppInstaller::finished);
    installer.install(file, sha256);
    if (!finished.isEmpty())
        return {InstallResult::Kind::Failed, {UpdateError::Code::Busy, "too early"}};
    [&] { QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 20'000); }();
    return finished.isEmpty() ? InstallResult{InstallResult::Kind::Failed, {UpdateError::Code::Busy, "no answer"}}
                              : finished.first().first().value<InstallResult>();
}

void TestInstallerStart::startsTheCheckedProgram()
{
    QTemporaryDir folder;
    const QString log = folder.filePath("started.log");
    const QByteArray program = "#!/bin/sh\necho \"$@\" > '" + log.toUtf8() + "'\n";
    const QString file = folder.filePath("OwlMate-0.2.0-windows-x64.exe");
    QVERIFY(FakePrograms::write(file, program));
    InstallerStart installer({QStringLiteral("/SILENT")});
    QCOMPARE(install(installer, file, FakePrograms::sha256(program)).kind, InstallResult::Kind::Quit);
    QTRY_COMPARE(FakePrograms::read(log), "/SILENT\n");
}

void TestInstallerStart::refusesAChangedProgram()
{
    QTemporaryDir folder;
    const QString log = folder.filePath("started.log");
    const QString file = folder.filePath("OwlMate-0.2.0-windows-x64.exe");
    QVERIFY(FakePrograms::write(file, "#!/bin/sh\necho started > '" + log.toUtf8() + "'\n"));
    InstallerStart installer;
    // Changed after it was checked
    const InstallResult result = install(installer, file, FakePrograms::sha256("the checked program"));
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QCOMPARE(result.error.code, UpdateError::Code::WrongChecksum);
    QTest::qWait(200);
    QVERIFY(!QFile::exists(log));
}

QTEST_GUILESS_MAIN(TestInstallerStart)
#include "tst_installer_start.moc"
