// SPDX-License-Identifier: GPL-3.0-or-later
#include "fake_programs.h"
#include "update/app_update_settings.h"
#include "update/appimage_installer.h"
#include "update/replace_and_restart.h"
#include "update/update_start.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QDir>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <functional>

using namespace std::chrono_literals;

namespace {

bool waitUntil(const std::function<bool()> &condition)
{
    QDeadlineTimer deadline(10s);
    while (!condition()) {
        if (deadline.hasExpired())
            return false;
        QTest::qWait(20);
    }
    return true;
}

} // namespace

// The AppImage replaces itself, with shell scripts in place of the versions
class TestAppImageInstaller : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void needsAnAppImage();
    void needsWritePermission();
    void replacesItselfAndStartsTheNewVersion();
    void comesBackIfTheNewVersionDoesNotStart();
    void comesBackIfTheNewVersionDoesNotAnswer();
    void refusesADifferentFile();
    void confirmsTheStartOnce();
    void acceptsOnlyItsOwnAppImage();
    void endsAVersionThatAnswersTooLate();
    void staysDuringAGameAgainstAFriend();
    void needsSpaceBesideTheAppImage();
    void goesOnWithoutAnswerAboutSpace();

private:
    InstallResult install(AppImageInstaller &installer, const QByteArray &content);
    // A version that never answers, and whether its process is gone
    QByteArray lateVersion();
    bool hasEnded();

    std::unique_ptr<QTemporaryDir> folder_;
    QString appImage_;
    QString download_;
    QString log_;
};

void TestAppImageInstaller::init()
{
    folder_ = std::make_unique<QTemporaryDir>();
    QVERIFY(QDir().mkpath(folder_->filePath("Programme")));
    appImage_ = folder_->filePath("Programme/OwlMate.AppImage");
    download_ = folder_->filePath("app-update/OwlMate-0.2.0-linux-x86_64.AppImage");
    log_ = folder_->filePath("started.log");
    QVERIFY(QDir().mkpath(folder_->filePath("app-update")));
    QVERIFY(FakePrograms::write(appImage_, "#!/bin/sh\n# old version\nexit 0\n"));
}

void TestAppImageInstaller::cleanup()
{
    QFile::setPermissions(folder_->filePath("Programme"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    folder_.reset();
}

InstallResult TestAppImageInstaller::install(AppImageInstaller &installer, const QByteArray &content)
{
    if (!FakePrograms::write(download_, content))
        return {InstallResult::Kind::Failed, {UpdateError::Code::CannotWrite, "test"}};
    QSignalSpy finished(&installer, &AppInstaller::finished);
    installer.install(download_, FakePrograms::sha256(content));
    if (!finished.isEmpty())
        return {InstallResult::Kind::Failed, {UpdateError::Code::Busy, "too early"}};
    [&] { QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 20'000); }();
    return finished.isEmpty() ? InstallResult{InstallResult::Kind::Failed, {UpdateError::Code::Busy, "no answer"}}
                              : finished.first().first().value<InstallResult>();
}

void TestAppImageInstaller::needsAnAppImage()
{
    for (const QString &path : {QString(), folder_->filePath("missing.AppImage"), folder_->filePath("Programme")}) {
        AppImageInstaller installer(path, folder_->filePath("markers"), 5s);
        QCOMPARE(installer.support().way, InstallWay::Manual);
        QCOMPARE(installer.support().reason, ManualReason::NotPackaged);
        QCOMPARE(install(installer, "new").kind, InstallResult::Kind::Failed);
    }
}

void TestAppImageInstaller::needsWritePermission()
{
    if (qEnvironmentVariable("USER") == u"root")
        QSKIP("Root may write everywhere");
    QVERIFY(QFile::setPermissions(folder_->filePath("Programme"), QFile::ReadOwner | QFile::ExeOwner));
    AppImageInstaller installer(appImage_, folder_->filePath("markers"), 5s);
    QCOMPARE(installer.support().way, InstallWay::Manual);
    QCOMPARE(installer.support().reason, ManualReason::NoWritePermission);
    QCOMPARE(installer.support().place, appImage_);
    QCOMPARE(install(installer, FakePrograms::startingVersion(log_)).kind, InstallResult::Kind::Failed);
    QVERIFY(FakePrograms::read(appImage_).contains("old version"));
}

void TestAppImageInstaller::replacesItselfAndStartsTheNewVersion()
{
    // As the runtime of the AppImage sets them
    qputenv("APPIMAGE", appImage_.toUtf8());
    qputenv("APPDIR", "/tmp/.mount_OwlMat1");
    const QByteArray path = qgetenv("PATH");
    qputenv("PATH", "/tmp/.mount_OwlMat1/usr/bin:" + path);
    AppImageInstaller installer(appImage_, folder_->filePath("markers"), 10s);
    QCOMPARE(installer.support().way, InstallWay::Replace);
    const QByteArray content = FakePrograms::startingVersion(log_);
    const InstallResult result = install(installer, content);
    qunsetenv("APPIMAGE");
    qunsetenv("APPDIR");
    qputenv("PATH", path);
    QCOMPARE(result.kind, InstallResult::Kind::Quit);
    QCOMPARE(FakePrograms::read(appImage_), content);
    QVERIFY(QFileInfo(appImage_).isExecutable());
    // Nothing is left beside it.
    QCOMPARE(QDir(folder_->filePath("Programme")).entryList(QDir::Files | QDir::Hidden), QStringList{"OwlMate.AppImage"});
    QCOMPARE(QDir(folder_->filePath("markers")).entryList(QDir::Files), QStringList());
    // The new one sets its own variables.
    const QByteArray log = FakePrograms::read(log_);
    QVERIFY2(log.startsWith(folder_->filePath("Programme").toUtf8() + " APPIMAGE=none APPDIR=none PATH="), log.constData());
    QVERIFY2(!log.contains(".mount_OwlMat1"), log.constData());
}

void TestAppImageInstaller::comesBackIfTheNewVersionDoesNotStart()
{
    const QByteArray old = FakePrograms::read(appImage_);
    AppImageInstaller installer(appImage_, folder_->filePath("markers"), 2s);
    const InstallResult result = install(installer, FakePrograms::brokenVersion());
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QCOMPARE(result.error.code, UpdateError::Code::StartFailed);
    QCOMPARE(FakePrograms::read(appImage_), old);
    QCOMPARE(QDir(folder_->filePath("Programme")).entryList(QDir::Files | QDir::Hidden), QStringList{"OwlMate.AppImage"});
}

void TestAppImageInstaller::comesBackIfTheNewVersionDoesNotAnswer()
{
    // Not executable at all
    const QByteArray old = FakePrograms::read(appImage_);
    QVERIFY(FakePrograms::write(download_, "not a program", false));
    AppImageInstaller installer(appImage_, folder_->filePath("markers"), 2s);
    QSignalSpy finished(&installer, &AppInstaller::finished);
    installer.install(download_, FakePrograms::sha256("not a program"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 20'000);
    // Either the start fails or nothing answers.
    const auto result = finished.first().first().value<InstallResult>();
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QCOMPARE(result.error.code, UpdateError::Code::StartFailed);
    QCOMPARE(FakePrograms::read(appImage_), old);
    QVERIFY(!QFile::exists(ReplaceAndRestart::oldPath(appImage_)));
    QVERIFY(!QFile::exists(AppImageInstaller::preparedPath(appImage_)));
}

void TestAppImageInstaller::refusesADifferentFile()
{
    const QByteArray old = FakePrograms::read(appImage_);
    QVERIFY(FakePrograms::write(download_, FakePrograms::startingVersion(log_)));
    AppImageInstaller installer(appImage_, folder_->filePath("markers"), 5s);
    QSignalSpy finished(&installer, &AppInstaller::finished);
    // The file changed after it was checked.
    installer.install(download_, FakePrograms::sha256("something else"));
    QTRY_COMPARE(finished.size(), 1);
    const auto result = finished.first().first().value<InstallResult>();
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QCOMPARE(result.error.code, UpdateError::Code::WrongChecksum);
    QCOMPARE(FakePrograms::read(appImage_), old);
    QVERIFY(!QFile::exists(AppImageInstaller::preparedPath(appImage_)));
    QVERIFY(!QFile::exists(log_));
}

void TestAppImageInstaller::confirmsTheStartOnce()
{
    const QString marker = folder_->filePath("marker");
    qputenv(kUpdateStartVariable, marker.toUtf8());
    confirmUpdatedStart();
    QVERIFY(QFile::exists(marker));
    // Programs that the app starts do not inherit it.
    QVERIFY(qEnvironmentVariableIsEmpty(kUpdateStartVariable));
    // Never overwrites a file
    QVERIFY(FakePrograms::write(log_, "keep", false));
    qputenv(kUpdateStartVariable, log_.toUtf8());
    confirmUpdatedStart();
    QCOMPARE(FakePrograms::read(log_), "keep");
    // Without the variable nothing happens.
    confirmUpdatedStart();
}

void TestAppImageInstaller::acceptsOnlyItsOwnAppImage()
{
    // Programs started by another AppImage, such as an editor, inherit its variables. Its file is not this app.
    const QString appDir = QFileInfo(QCoreApplication::applicationFilePath()).absolutePath();
    const auto support = [] {
        const std::unique_ptr<AppInstaller> installer(createAppInstaller(nullptr));
        return installer->support();
    };
    qputenv("APPIMAGE", appImage_.toUtf8());
    qunsetenv("APPDIR");
    QCOMPARE(support().way, InstallWay::Manual);
    QCOMPARE(support().reason, ManualReason::NotPackaged);
    qputenv("APPDIR", folder_->filePath("Programme").toUtf8());
    QCOMPARE(support().reason, ManualReason::NotPackaged);
    // A folder that only begins like the one of the program
    qputenv("APPDIR", (appDir.chopped(1)).toUtf8());
    QCOMPARE(support().reason, ManualReason::NotPackaged);
    // As the runtime of this AppImage sets them
    qputenv("APPDIR", appDir.toUtf8());
    QCOMPARE(support().way, InstallWay::Replace);
    QCOMPARE(support().place, appImage_);
    // Through a link to the same folder
    const QString link = folder_->filePath("mounted");
    QVERIFY(QFile::link(appDir, link));
    qputenv("APPDIR", link.toUtf8());
    QCOMPARE(support().way, InstallWay::Replace);
    qunsetenv("APPIMAGE");
    qunsetenv("APPDIR");
    QCOMPARE(support().reason, ManualReason::NotPackaged);
}

void TestAppImageInstaller::endsAVersionThatAnswersTooLate()
{
    const QByteArray old = FakePrograms::read(appImage_);
    AppImageInstaller installer(appImage_, folder_->filePath("markers"), 300ms);
    const InstallResult result = install(installer, lateVersion());
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QCOMPARE(result.error.code, UpdateError::Code::StartFailed);
    QCOMPARE(FakePrograms::read(appImage_), old);
    // Not running beside the old one
    QVERIFY(hasEnded());
}

void TestAppImageInstaller::staysDuringAGameAgainstAFriend()
{
    const QByteArray old = FakePrograms::read(appImage_);
    AppImageInstaller installer(appImage_, folder_->filePath("markers"), 10s);
    // Begun while the copy was made
    installer.setLockCheck([] { return true; });
    InstallResult result = install(installer, FakePrograms::startingVersion(log_));
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QCOMPARE(result.error.code, UpdateError::Code::Locked);
    QCOMPARE(FakePrograms::read(appImage_), old);
    QVERIFY(!QFile::exists(log_));
    QCOMPARE(QDir(folder_->filePath("Programme")).entryList(QDir::Files | QDir::Hidden), QStringList{"OwlMate.AppImage"});

    // Begun while the new version starts: that one is ended, and the old one comes back.
    int asked = 0;
    installer.setLockCheck([&asked] { return ++asked > 1; });
    result = install(installer, lateVersion());
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QCOMPARE(result.error.code, UpdateError::Code::Locked);
    QCOMPARE(FakePrograms::read(appImage_), old);
    QCOMPARE(QDir(folder_->filePath("Programme")).entryList(QDir::Files | QDir::Hidden), QStringList{"OwlMate.AppImage"});
    QVERIFY(hasEnded());

    // Begun just when the new version answers: it runs, but this one goes on and keeps its file.
    const QString markers = folder_->filePath("markers");
    installer.setLockCheck([&markers] { return !QDir(markers).entryList(QDir::Files).isEmpty(); });
    const QByteArray content = FakePrograms::startingVersion(log_);
    result = install(installer, content);
    QCOMPARE(result.kind, InstallResult::Kind::Quit);
    QCOMPARE(FakePrograms::read(appImage_), content);
    QCOMPARE(FakePrograms::read(ReplaceAndRestart::oldPath(appImage_)), old);
    // The next installation removes it.
    installer.setLockCheck({});
    QCOMPARE(install(installer, FakePrograms::startingVersion(log_)).kind, InstallResult::Kind::Quit);
    QCOMPARE(QDir(folder_->filePath("Programme")).entryList(QDir::Files | QDir::Hidden), QStringList{"OwlMate.AppImage"});
}

void TestAppImageInstaller::needsSpaceBesideTheAppImage()
{
    // The download had enough, but the folder of the AppImage is on a fuller disk.
    const QByteArray old = FakePrograms::read(appImage_);
    QStringList asked;
    AppImageInstaller installer(appImage_, folder_->filePath("markers"), 5s, nullptr, [&asked](const QString &folder) {
        asked.append(folder);
        return qint64(10);
    });
    const InstallResult result = install(installer, FakePrograms::startingVersion(log_));
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QCOMPARE(result.error.code, UpdateError::Code::NoSpace);
    QCOMPARE(asked, QStringList{folder_->filePath("Programme")});
    QCOMPARE(FakePrograms::read(appImage_), old);
    QVERIFY(!QFile::exists(AppImageInstaller::preparedPath(appImage_)));
}

void TestAppImageInstaller::goesOnWithoutAnswerAboutSpace()
{
    // Some file systems do not tell. The copy itself still reports a full disk.
    AppImageInstaller installer(appImage_, folder_->filePath("markers"), 5s, nullptr, [](const QString &) { return qint64(-1); });
    const QByteArray content = FakePrograms::startingVersion(log_);
    QCOMPARE(install(installer, content).kind, InstallResult::Kind::Quit);
    QCOMPARE(FakePrograms::read(appImage_), content);
}

QByteArray TestAppImageInstaller::lateVersion()
{
    // Does not answer for longer than any test waits. Without exec, so that its process keeps the path of the file.
    return "#!/bin/sh\nwhile :; do sleep 0.1; done\n";
}

bool TestAppImageInstaller::hasEnded()
{
    // The system may end the version before it has run a single command, so the test looks for every process that
    // runs a file of this test, by its command line. Only the processes of this test can have the temporary folder
    // in it.
    const QByteArray folder = folder_->path().toUtf8();
    return waitUntil([&folder] {
        QProcess ps;
        ps.start(QStringLiteral("ps"), {"-A", "-ww", "-o", "args="});
        if (!ps.waitForFinished(5000) || ps.exitCode() != 0)
            return false;
        return !ps.readAllStandardOutput().contains(folder);
    });
}

QTEST_GUILESS_MAIN(TestAppImageInstaller)
#include "tst_appimage_installer.moc"
