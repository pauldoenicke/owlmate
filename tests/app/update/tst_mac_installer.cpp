// SPDX-License-Identifier: GPL-3.0-or-later
#include "fake_programs.h"
#include "update/mac_installer.h"
#include "update/replace_and_restart.h"

#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace std::chrono_literals;

// The logic of the installation on macOS, with shell scripts in place of hdiutil and ditto, so that it runs on Linux too
class TestMacInstaller : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void needsABundle();
    void opensThePackageWithoutWritePermission();
    void replacesTheBundleAndStartsIt();
    void opensThePackageIfItCannotBeAttached();
    void opensThePackageIfItContainsNoApp();
    void opensThePackageIfTheCopyFails();
    void comesBackIfTheNewVersionDoesNotStart();
    void endsAVersionThatAnswersTooLate();
    void refusesAChangedPackage();

private:
    // A .dmg, which the fake hdiutil "attaches" by copying the folder that the file names
    QString package(const QByteArray &program, bool withApp = true);
    InstallResult install(MacInstaller &installer, const QString &file);
    MacInstaller::Tools tools(const QString &ditto = {});

    std::unique_ptr<QTemporaryDir> folder_;
    QString bundle_;
    QString log_;
    QStringList opened_;
};

void TestMacInstaller::init()
{
    folder_ = std::make_unique<QTemporaryDir>();
    opened_.clear();
    bundle_ = folder_->filePath("Applications/OwlMate.app");
    log_ = folder_->filePath("started.log");
    QVERIFY(QDir().mkpath(bundle_ + "/Contents/MacOS"));
    QVERIFY(FakePrograms::write(bundle_ + "/Contents/MacOS/OwlMate", "#!/bin/sh\n# old version\nexit 0\n"));
    QVERIFY(FakePrograms::write(folder_->filePath("hdiutil"),
                                "#!/bin/sh\n"
                                "echo \"$@\" >> '" + folder_->filePath("hdiutil.log").toUtf8() + "'\n"
                                "if [ \"$1\" = attach ]; then\n"
                                "  shift\n"
                                "  while [ \"$1\" != -mountpoint ]; do shift; done\n"
                                "  content=$(cat \"$3\") || exit 1\n"
                                "  [ -d \"$content\" ] || exit 1\n"
                                "  cp -R \"$content\"/. \"$2\"\n"
                                "else\n"
                                "  rm -rf \"$2\"/OwlMate.app\n"
                                "fi\n"));
    QVERIFY(FakePrograms::write(folder_->filePath("ditto"), "#!/bin/sh\ncp -R \"$1\" \"$2\"\n"));
    QVERIFY(FakePrograms::write(folder_->filePath("broken-ditto"), "#!/bin/sh\nexit 1\n"));
}

void TestMacInstaller::cleanup()
{
    QFile::setPermissions(folder_->filePath("Applications"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    folder_.reset();
}

QString TestMacInstaller::package(const QByteArray &program, bool withApp)
{
    const QString content = folder_->filePath("dmg-content");
    QDir(content).removeRecursively();
    QDir().mkpath(content + (withApp ? "/OwlMate.app/Contents/MacOS" : "/Other"));
    if (withApp)
        FakePrograms::write(content + "/OwlMate.app/Contents/MacOS/OwlMate", program);
    const QString file = folder_->filePath("OwlMate-0.2.0-macos-universal.dmg");
    FakePrograms::write(file, content.toUtf8(), false);
    return file;
}

MacInstaller::Tools TestMacInstaller::tools(const QString &ditto)
{
    return {folder_->filePath("hdiutil"), ditto.isEmpty() ? folder_->filePath("ditto") : ditto,
            [this](const QString &file) {
                opened_.append(file);
                return true;
            },
            10s};
}

InstallResult TestMacInstaller::install(MacInstaller &installer, const QString &file)
{
    QSignalSpy finished(&installer, &AppInstaller::finished);
    installer.install(file, FakePrograms::sha256(FakePrograms::read(file)));
    if (!finished.isEmpty())
        return {InstallResult::Kind::Failed, {UpdateError::Code::Busy, "too early"}};
    [&] { QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 20'000); }();
    return finished.isEmpty() ? InstallResult{InstallResult::Kind::Failed, {UpdateError::Code::Busy, "no answer"}}
                              : finished.first().first().value<InstallResult>();
}

void TestMacInstaller::needsABundle()
{
    MacInstaller installer({}, folder_->filePath("markers"), 5s, tools());
    QCOMPARE(installer.support().way, InstallWay::Manual);
    QCOMPARE(installer.support().reason, ManualReason::NotPackaged);
    // A test program does not run from a bundle.
    QCOMPARE(MacInstaller::runningBundle(), QString());
}

void TestMacInstaller::opensThePackageWithoutWritePermission()
{
    if (qEnvironmentVariable("USER") == u"root")
        QSKIP("Root may write everywhere");
    QVERIFY(QFile::setPermissions(folder_->filePath("Applications"), QFile::ReadOwner | QFile::ExeOwner));
    MacInstaller installer(bundle_, folder_->filePath("markers"), 5s, tools());
    QCOMPARE(installer.support().way, InstallWay::OpenPackage);
    QCOMPARE(installer.support().reason, ManualReason::NoWritePermission);
    const QString file = package(FakePrograms::startingVersion(log_));
    QCOMPARE(install(installer, file).kind, InstallResult::Kind::ManualSteps);
    QCOMPARE(opened_, QStringList{file});
    QVERIFY(FakePrograms::read(bundle_ + "/Contents/MacOS/OwlMate").contains("old version"));
    QVERIFY(!QFile::exists(folder_->filePath("hdiutil.log")));
}

void TestMacInstaller::replacesTheBundleAndStartsIt()
{
    MacInstaller installer(bundle_, folder_->filePath("markers"), 10s, tools());
    QCOMPARE(installer.support().way, InstallWay::Replace);
    const QByteArray program = FakePrograms::startingVersion(log_);
    QCOMPARE(install(installer, package(program)).kind, InstallResult::Kind::Quit);
    QCOMPARE(FakePrograms::read(bundle_ + "/Contents/MacOS/OwlMate"), program);
    QVERIFY(QFile::exists(log_));
    QVERIFY(opened_.isEmpty());
    QCOMPARE(QDir(folder_->filePath("Applications")).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot),
             QStringList{"OwlMate.app"});
    // Attached read-only, without the Finder, and detached again
    const QList<QByteArray> calls = FakePrograms::read(folder_->filePath("hdiutil.log")).trimmed().split('\n');
    QCOMPARE(calls.size(), 2);
    QVERIFY(calls.first().startsWith("attach -nobrowse -readonly -noautoopen -mountpoint "));
    QVERIFY(calls.last().startsWith("detach "));
    QCOMPARE(QDir(folder_->filePath("markers")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), QStringList());
}

void TestMacInstaller::opensThePackageIfItCannotBeAttached()
{
    MacInstaller installer(bundle_, folder_->filePath("markers"), 5s, tools());
    const QString file = folder_->filePath("damaged.dmg");
    QVERIFY(FakePrograms::write(file, "/does/not/exist", false));
    QCOMPARE(install(installer, file).kind, InstallResult::Kind::ManualSteps);
    QCOMPARE(opened_, QStringList{file});
    QVERIFY(FakePrograms::read(bundle_ + "/Contents/MacOS/OwlMate").contains("old version"));

    // Not even hdiutil, and opening fails as well
    MacInstaller without(bundle_, folder_->filePath("markers"), 5s, {folder_->filePath("missing"), folder_->filePath("ditto"), {}, 5s});
    const InstallResult result = install(without, file);
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QVERIFY(FakePrograms::read(bundle_ + "/Contents/MacOS/OwlMate").contains("old version"));
}

void TestMacInstaller::opensThePackageIfItContainsNoApp()
{
    MacInstaller installer(bundle_, folder_->filePath("markers"), 5s, tools());
    QCOMPARE(install(installer, package({}, false)).kind, InstallResult::Kind::ManualSteps);
    QCOMPARE(opened_.size(), 1);
    QVERIFY(FakePrograms::read(folder_->filePath("hdiutil.log")).contains("detach"));
    QVERIFY(FakePrograms::read(bundle_ + "/Contents/MacOS/OwlMate").contains("old version"));
}

void TestMacInstaller::opensThePackageIfTheCopyFails()
{
    MacInstaller installer(bundle_, folder_->filePath("markers"), 5s, tools(folder_->filePath("broken-ditto")));
    QCOMPARE(install(installer, package(FakePrograms::startingVersion(log_))).kind, InstallResult::Kind::ManualSteps);
    QCOMPARE(opened_.size(), 1);
    QVERIFY(FakePrograms::read(bundle_ + "/Contents/MacOS/OwlMate").contains("old version"));
    QCOMPARE(QDir(folder_->filePath("Applications")).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot),
             QStringList{"OwlMate.app"});
}

void TestMacInstaller::comesBackIfTheNewVersionDoesNotStart()
{
    MacInstaller installer(bundle_, folder_->filePath("markers"), 2s, tools());
    const InstallResult result = install(installer, package(FakePrograms::brokenVersion()));
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QCOMPARE(result.error.code, UpdateError::Code::StartFailed);
    QVERIFY(FakePrograms::read(bundle_ + "/Contents/MacOS/OwlMate").contains("old version"));
    QVERIFY(!QFileInfo::exists(ReplaceAndRestart::oldPath(bundle_)));
}

void TestMacInstaller::endsAVersionThatAnswersTooLate()
{
    // A real program, whose path macOS compares before it ends the process
    const QByteArray late = FakePrograms::read(QStringLiteral(LATE_VERSION));
    QVERIFY(!late.isEmpty());
    MacInstaller installer(bundle_, folder_->filePath("markers"), 300ms, tools());
    const InstallResult result = install(installer, package(late));
    QCOMPARE(result.kind, InstallResult::Kind::Failed);
    QCOMPARE(result.error.code, UpdateError::Code::StartFailed);
    QVERIFY(FakePrograms::read(bundle_ + "/Contents/MacOS/OwlMate").contains("old version"));
    // Not running beside the old one
    QVERIFY(FakePrograms::noneRunsFrom(folder_->path()));
}

void TestMacInstaller::refusesAChangedPackage()
{
    for (const QString &bundle : {bundle_, QString()}) {
        // Without a bundle, the package would only be opened.
        MacInstaller installer(bundle, folder_->filePath("markers"), 5s, tools());
        const QString file = package(FakePrograms::startingVersion(log_));
        QSignalSpy finished(&installer, &AppInstaller::finished);
        // Changed after it was checked
        installer.install(file, FakePrograms::sha256("the checked package"));
        QTRY_COMPARE(finished.size(), 1);
        const auto result = finished.first().first().value<InstallResult>();
        QCOMPARE(result.kind, InstallResult::Kind::Failed);
        QCOMPARE(result.error.code, UpdateError::Code::WrongChecksum);
        QVERIFY(!QFile::exists(folder_->filePath("hdiutil.log")));
        QVERIFY(opened_.isEmpty());
        QVERIFY(FakePrograms::read(bundle_ + "/Contents/MacOS/OwlMate").contains("old version"));
    }
}

QTEST_GUILESS_MAIN(TestMacInstaller)
#include "tst_mac_installer.moc"
