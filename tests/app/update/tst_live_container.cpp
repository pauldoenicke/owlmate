// SPDX-License-Identifier: GPL-3.0-or-later
#include "fake_opener.h"
#include "update/live_container.h"
#include "update/live_container_installer.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QUrlQuery>

// The iPhone inside LiveContainer: whether OwlMate runs there, the addresses for LiveContainer, and that only a checked
// file ever reaches it
class TestLiveContainer : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void detectsTheMode_data();
    void detectsTheMode();
    void buildsTheInstallAddress_data();
    void buildsTheInstallAddress();
    void namesThePlaceInFiles();
    void removesInstalledPackages();

    void outsideOnlyThePage();
    void multitaskHandsOverTheCheckedFile();
    void multitaskNeverHandsOverAChangedFile();
    void multitaskHandsOverNothingDuringAGame();
    void multitaskReportsARefusal();
    void normalModePutsTheCheckedFileIntoFiles();
    void normalModeChecksTheFileBeforeSwitching();
    void normalModeSwitchesNotDuringAGame();
    void normalModeKeepsTheCopyWhenAGameBeginsMeanwhile();
    void normalModeReportsARefusal();
    void normalModeKeepsNothingOfAWrongFile();
    void sharedAppGetsOnlyThePage();
    void discardingDeletesTheCopy();

private:
    QString package(const QByteArray &content, const QString &name = QStringLiteral("OwlMate-0.2.0-ios-unsigniert.ipa"));
    static QByteArray sum(const QByteArray &content) { return QCryptographicHash::hash(content, QCryptographicHash::Sha256); }
    LiveContainerInstaller::Setup setup(LiveContainerMode mode) const;
    // Waits for the one answer of the installer
    static InstallResult result(QSignalSpy &spy);

    std::unique_ptr<QTemporaryDir> folder_;
    QString lcHome_;
    QString documents_;
    FakeOpener opener_;
};

void TestLiveContainer::init()
{
    folder_ = std::make_unique<QTemporaryDir>();
    lcHome_ = folder_->filePath("LiveContainer");
    documents_ = lcHome_ + "/Documents/Data/Application/1A2B3C4D-AAAA-BBBB-CCCC-DDDDEEEEFFFF/Documents";
    QVERIFY(QDir().mkpath(documents_));
    QVERIFY(QDir().mkpath(folder_->filePath("app-update")));
    opener_ = {};
}

QString TestLiveContainer::package(const QByteArray &content, const QString &name)
{
    const QString path = folder_->filePath("app-update/" + name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size())
        qFatal("Cannot write %s", qPrintable(path));
    return path;
}

LiveContainerInstaller::Setup TestLiveContainer::setup(LiveContainerMode mode) const
{
    return {mode, lcHome_, documents_, QStringLiteral("0.1.0")};
}

InstallResult TestLiveContainer::result(QSignalSpy &spy)
{
    if (spy.isEmpty() && !spy.wait(5000) && spy.isEmpty())
        qFatal("The installer does not answer");
    // Every thread of the installer has ended before it answers, so a second answer could only wait in the queue.
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
    if (spy.size() != 1)
        qFatal("The installer answered %d times", static_cast<int>(spy.size()));
    return spy.takeFirst().at(0).value<InstallResult>();
}

void TestLiveContainer::detectsTheMode_data()
{
    QTest::addColumn<QString>("lcHome");
    QTest::addColumn<QString>("lpHome");
    QTest::addColumn<LiveContainerMode>("mode");
    QTest::newRow("outside") << QString() << QString() << LiveContainerMode::None;
    QTest::newRow("normal") << "/var/mobile/Containers/Data/Application/LC" << QString() << LiveContainerMode::Normal;
    QTest::newRow("multitask") << "/var/mobile/Containers/Data/Application/LC" << "/var/mobile/Containers/Data/PluginKitPlugin/LP"
                               << LiveContainerMode::Multitask;
    // Only LiveProcess without LiveContainer does not exist.
    QTest::newRow("only LiveProcess") << QString() << "/var/mobile/LP" << LiveContainerMode::None;
    QTest::newRow("relative") << "LiveContainer" << QString() << LiveContainerMode::None;
    QTest::newRow("blank") << "   " << QString() << LiveContainerMode::None;
    QTest::newRow("odd LiveProcess") << "/var/mobile/LC" << "yes" << LiveContainerMode::Normal;
}

void TestLiveContainer::detectsTheMode()
{
    QFETCH(QString, lcHome);
    QFETCH(QString, lpHome);
    QFETCH(LiveContainerMode, mode);
    QCOMPARE(liveContainerMode(lcHome, lpHome), mode);
}

void TestLiveContainer::buildsTheInstallAddress_data()
{
    QTest::addColumn<QString>("file");
    QTest::addColumn<QByteArray>("address");
    QTest::newRow("plain") << "/var/mobile/Library/app-update/OwlMate-0.2.0-ios-unsigniert.ipa"
                           << QByteArray("livecontainer://install?url=file%3A%2F%2F%2Fvar%2Fmobile%2FLibrary%2Fapp-update%2F"
                                         "OwlMate-0.2.0-ios-unsigniert.ipa");
    // Encoded twice, because LiveContainer decodes the query once and then reads a URL
    QTest::newRow("space") << "/var/Application Support/a b.ipa"
                           << QByteArray("livecontainer://install?url=file%3A%2F%2F%2Fvar%2FApplication%2520Support%2Fa%2520b.ipa");
    QTest::newRow("special") << "/var/ä#?&+%=.ipa"
                             << QByteArray("livecontainer://install?url=file%3A%2F%2F%2Fvar%2F%25C3%25A4%2523%253F%26%2B%2525%3D.ipa");
    QTest::newRow("upper case") << "/var/A.IPA" << QByteArray("livecontainer://install?url=file%3A%2F%2F%2Fvar%2FA.IPA");
    QTest::newRow("no ipa") << "/var/OwlMate.AppImage" << QByteArray();
    QTest::newRow("ipa in the middle") << "/var/a.ipa.zip" << QByteArray();
    QTest::newRow("only the end") << "/var/.ipa" << QByteArray();
    QTest::newRow("relative") << "app-update/a.ipa" << QByteArray();
    QTest::newRow("empty") << QString() << QByteArray();
}

void TestLiveContainer::buildsTheInstallAddress()
{
    QFETCH(QString, file);
    QFETCH(QByteArray, address);
    const QByteArray url = liveContainerInstallUrl(file);
    QCOMPARE(url, address);
    if (url.isEmpty())
        return;
    // Read back as LiveContainer does: the query decoded once, then a file URL
    const QUrl outer = QUrl::fromEncoded(url, QUrl::StrictMode);
    QVERIFY(outer.isValid());
    QCOMPARE(outer.scheme(), "livecontainer");
    QCOMPARE(outer.host(), "install");
    const QString inner = QUrlQuery(outer).queryItemValue("url", QUrl::FullyDecoded);
    const QUrl fileUrl = QUrl::fromEncoded(inner.toLatin1(), QUrl::StrictMode);
    QVERIFY(fileUrl.isValid());
    QCOMPARE(fileUrl.scheme(), "file");
    QCOMPARE(fileUrl.toLocalFile(), file);
}

void TestLiveContainer::namesThePlaceInFiles()
{
    QCOMPARE(liveContainerFilesPlace(documents_, lcHome_), "LiveContainer › Data › Application › 1A2B3C4D… › Documents");
#ifndef Q_OS_WIN
    // Also through a link, as /var and /private/var on iOS. QFile::link() makes a shortcut on Windows instead.
    QVERIFY(QFile::link(lcHome_, folder_->filePath("link")));
    QCOMPARE(liveContainerFilesPlace(documents_, folder_->filePath("link")), "LiveContainer › Data › Application › 1A2B3C4D… › Documents");
#endif
    // Shared apps lie in the app group, which Files does not show.
    QCOMPARE(liveContainerFilesPlace(folder_->filePath("group/LiveContainer/Data/Application/X/Documents"), lcHome_), QString());
    QCOMPARE(liveContainerFilesPlace(lcHome_ + "/Documents", lcHome_), QString());
    QCOMPARE(liveContainerFilesPlace(lcHome_ + "/DocumentsElsewhere/X", lcHome_), QString());
    QCOMPARE(liveContainerFilesPlace(documents_, QString()), QString());
}

void TestLiveContainer::removesInstalledPackages()
{
    const QStringList names{"OwlMate-0.1.0-ios-unsigniert.ipa", "OwlMate-0.0.9-ios-unsigniert.ipa", "OwlMate-0.2.0-ios-unsigniert.ipa",
                            "OwlMate-kaputt-ios-unsigniert.ipa", "Partie.pgn", "OwlMate-0.0.1-android-arm64.apk"};
    for (const QString &name : names) {
        QFile file(QDir(documents_).filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    removeInstalledPackages(documents_, "0.1.0");
    QStringList left = QDir(documents_).entryList(QDir::Files);
    left.sort();
    // The new version waits, the rest is installed or no version. Files of the user stay.
    QCOMPARE(left, QStringList({"OwlMate-0.0.1-android-arm64.apk", "OwlMate-0.2.0-ios-unsigniert.ipa", "Partie.pgn"}));
}

void TestLiveContainer::outsideOnlyThePage()
{
    std::unique_ptr<AppInstaller> installer(createIosInstaller({}, {}, documents_, "0.1.0", opener_.function(), nullptr));
    const InstallSupport support = installer->support();
    QCOMPARE(support.way, InstallWay::Manual);
    QCOMPARE(support.reason, ManualReason::NotPossible);
    QVERIFY(!installer->canOpenInstallerApp());
    // Also with a stray LiveProcess variable
    installer.reset(createIosInstaller({}, "/var/LP", documents_, "0.1.0", opener_.function(), nullptr));
    QCOMPARE(installer->support().way, InstallWay::Manual);
    QSignalSpy spy(installer.get(), &AppInstaller::finished);
    installer->install(package("x"), sum("x"));
    QCOMPARE(result(spy).kind, InstallResult::Kind::Failed);
    QVERIFY(opener_.urls.isEmpty());

    installer.reset(createIosInstaller(lcHome_, {}, documents_, "0.1.0", opener_.function(), nullptr));
    QCOMPARE(installer->support().way, InstallWay::LiveContainerFiles);
    installer.reset(createIosInstaller(lcHome_, "/var/LP", documents_, "0.1.0", opener_.function(), nullptr));
    QCOMPARE(installer->support().way, InstallWay::LiveContainer);
}

void TestLiveContainer::multitaskHandsOverTheCheckedFile()
{
    LiveContainerInstaller installer(setup(LiveContainerMode::Multitask), opener_.function());
    QCOMPARE(installer.support().way, InstallWay::LiveContainer);
    QSignalSpy spy(&installer, &AppInstaller::finished);
    const QString file = package("new version\n");
    installer.install(file, sum("new version\n"));
    QCOMPARE(result(spy).kind, InstallResult::Kind::HandedOver);
    // The local file that was checked, never the address on GitHub
    QCOMPARE(opener_.urls, QByteArrayList{liveContainerInstallUrl(file)});
    QVERIFY(QFile::exists(file));
    // Nothing goes to Files in this mode.
    QVERIFY(QDir(documents_).isEmpty());
}

void TestLiveContainer::multitaskNeverHandsOverAChangedFile()
{
    LiveContainerInstaller installer(setup(LiveContainerMode::Multitask), opener_.function());
    QSignalSpy spy(&installer, &AppInstaller::finished);
    // Changed after the download was checked
    installer.install(package("changed\n"), sum("new version\n"));
    const InstallResult answer = result(spy);
    QCOMPARE(answer.kind, InstallResult::Kind::Failed);
    QCOMPARE(answer.error.code, UpdateError::Code::WrongChecksum);
    // Without a checksum at all
    installer.install(package("new version\n"), {});
    QCOMPARE(result(spy).error.code, UpdateError::Code::WrongChecksum);
    // Gone
    installer.install(folder_->filePath("app-update/missing.ipa"), sum("x"));
    QCOMPARE(result(spy).kind, InstallResult::Kind::Failed);
    QVERIFY(opener_.urls.isEmpty());
}

void TestLiveContainer::multitaskHandsOverNothingDuringAGame()
{
    LiveContainerInstaller installer(setup(LiveContainerMode::Multitask), opener_.function());
    bool locked = true;
    installer.setLockCheck([&locked] { return locked; });
    QSignalSpy spy(&installer, &AppInstaller::finished);
    installer.install(package("new version\n"), sum("new version\n"));
    const InstallResult answer = result(spy);
    QCOMPARE(answer.kind, InstallResult::Kind::Failed);
    QCOMPARE(answer.error.code, UpdateError::Code::Locked);
    QVERIFY(opener_.urls.isEmpty());
    locked = false;
    installer.install(package("new version\n"), sum("new version\n"));
    QCOMPARE(result(spy).kind, InstallResult::Kind::HandedOver);
}

void TestLiveContainer::multitaskReportsARefusal()
{
    opener_.opens = false;
    LiveContainerInstaller installer(setup(LiveContainerMode::Multitask), opener_.function());
    QSignalSpy spy(&installer, &AppInstaller::finished);
    installer.install(package("new version\n"), sum("new version\n"));
    const InstallResult answer = result(spy);
    QCOMPARE(answer.kind, InstallResult::Kind::Failed);
    QCOMPARE(answer.error.code, UpdateError::Code::StartFailed);
    QCOMPARE(opener_.urls.size(), 1);
    // A file that is no .ipa is never offered to LiveContainer.
    opener_.opens = true;
    installer.install(package("new version\n", "OwlMate-0.2.0-linux-x86_64.AppImage"), sum("new version\n"));
    QCOMPARE(result(spy).error.code, UpdateError::Code::StartFailed);
    QCOMPARE(opener_.urls.size(), 1);
}

void TestLiveContainer::normalModePutsTheCheckedFileIntoFiles()
{
    LiveContainerInstaller installer(setup(LiveContainerMode::Normal), opener_.function());
    const InstallSupport support = installer.support();
    QCOMPARE(support.way, InstallWay::LiveContainerFiles);
    QCOMPARE(support.place, "LiveContainer › Data › Application › 1A2B3C4D… › Documents");
    QSignalSpy spy(&installer, &AppInstaller::finished);
    installer.install(package("new version\n"), sum("new version\n"));
    QCOMPARE(result(spy).kind, InstallResult::Kind::ManualSteps);
    // LiveContainer cannot install while OwlMate runs in its process, so nothing is opened yet.
    QVERIFY(opener_.urls.isEmpty());
    const QString copy = documents_ + "/OwlMate-0.2.0-ios-unsigniert.ipa";
    QCOMPARE(installer.prepared(), copy);
    {
        // Closed again, because Windows cannot remove an open file
        QFile file(copy);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), "new version\n");
    }
    QVERIFY(installer.canOpenInstallerApp());

    installer.openInstallerApp();
    QCOMPARE(result(spy).kind, InstallResult::Kind::HandedOver);
    QCOMPARE(opener_.urls, QByteArrayList{"livecontainer://livecontainer-launch?bundle-name=ui"});
    // The file stays for LiveContainer.
    QVERIFY(QFile::exists(copy));

    // At the next start of the same version it waits, once the new version runs it goes.
    LiveContainerInstaller again(setup(LiveContainerMode::Normal), opener_.function());
    QVERIFY(QFile::exists(copy));
    LiveContainerInstaller::Setup updated = setup(LiveContainerMode::Normal);
    updated.running = "0.2.0";
    LiveContainerInstaller newVersion(updated, opener_.function());
    QVERIFY(!QFile::exists(copy));
}

void TestLiveContainer::normalModeChecksTheFileBeforeSwitching()
{
    LiveContainerInstaller installer(setup(LiveContainerMode::Normal), opener_.function());
    QSignalSpy spy(&installer, &AppInstaller::finished);
    installer.install(package("new version\n"), sum("new version\n"));
    QCOMPARE(result(spy).kind, InstallResult::Kind::ManualSteps);
    // Something in Files changes the copy.
    QFile file(installer.prepared());
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("changed\n");
    file.close();
    installer.openInstallerApp();
    const InstallResult answer = result(spy);
    QCOMPARE(answer.kind, InstallResult::Kind::Failed);
    QCOMPARE(answer.error.code, UpdateError::Code::WrongChecksum);
    QVERIFY(opener_.urls.isEmpty());
    // Deleted, so that it is never installed
    QVERIFY(QDir(documents_).isEmpty());
    QVERIFY(!installer.canOpenInstallerApp());
    installer.openInstallerApp();
    QCOMPARE(result(spy).kind, InstallResult::Kind::Failed);
    QVERIFY(opener_.urls.isEmpty());
}

void TestLiveContainer::normalModeSwitchesNotDuringAGame()
{
    LiveContainerInstaller installer(setup(LiveContainerMode::Normal), opener_.function());
    bool locked = true;
    installer.setLockCheck([&locked] { return locked; });
    QSignalSpy spy(&installer, &AppInstaller::finished);
    installer.install(package("new version\n"), sum("new version\n"));
    QCOMPARE(result(spy).error.code, UpdateError::Code::Locked);
    QVERIFY(QDir(documents_).isEmpty());

    locked = false;
    installer.install(package("new version\n"), sum("new version\n"));
    QCOMPARE(result(spy).kind, InstallResult::Kind::ManualSteps);
    locked = true;
    installer.openInstallerApp();
    QCOMPARE(result(spy).error.code, UpdateError::Code::Locked);
    QVERIFY(opener_.urls.isEmpty());
    // The file waits for the end of the game.
    QVERIFY(installer.canOpenInstallerApp());
}

void TestLiveContainer::normalModeKeepsTheCopyWhenAGameBeginsMeanwhile()
{
    LiveContainerInstaller installer(setup(LiveContainerMode::Normal), opener_.function());
    // Free before the copy, locked right after it
    int asked = 0;
    installer.setLockCheck([&asked] { return ++asked > 1; });
    QSignalSpy spy(&installer, &AppInstaller::finished);
    installer.install(package("new version\n"), sum("new version\n"));
    const InstallResult answer = result(spy);
    QCOMPARE(answer.kind, InstallResult::Kind::Failed);
    QCOMPARE(answer.error.code, UpdateError::Code::Locked);
    QCOMPARE(asked, 2);
    // Kept as after a lock before the switch, so that it can be used after the game or discarded
    QVERIFY(installer.canOpenInstallerApp());
    QVERIFY(QFile::exists(documents_ + "/OwlMate-0.2.0-ios-unsigniert.ipa"));
    QVERIFY(opener_.urls.isEmpty());
    installer.setLockCheck({});
    installer.openInstallerApp();
    QCOMPARE(result(spy).kind, InstallResult::Kind::HandedOver);
    installer.discardCopies();
    QVERIFY(QDir(documents_).isEmpty());
}

void TestLiveContainer::normalModeReportsARefusal()
{
    opener_.opens = false;
    LiveContainerInstaller installer(setup(LiveContainerMode::Normal), opener_.function());
    QSignalSpy spy(&installer, &AppInstaller::finished);
    installer.install(package("new version\n"), sum("new version\n"));
    QCOMPARE(result(spy).kind, InstallResult::Kind::ManualSteps);
    installer.openInstallerApp();
    const InstallResult answer = result(spy);
    QCOMPARE(answer.kind, InstallResult::Kind::Failed);
    QCOMPARE(answer.error.code, UpdateError::Code::StartFailed);
    // The file stays, so that the user can open LiveContainer without OwlMate.
    QVERIFY(installer.canOpenInstallerApp());
    QVERIFY(QFile::exists(installer.prepared()));
}

void TestLiveContainer::normalModeKeepsNothingOfAWrongFile()
{
    LiveContainerInstaller installer(setup(LiveContainerMode::Normal), opener_.function());
    QSignalSpy spy(&installer, &AppInstaller::finished);
    installer.install(package("changed\n"), sum("new version\n"));
    QCOMPARE(result(spy).error.code, UpdateError::Code::WrongChecksum);
    QVERIFY(QDir(documents_).isEmpty());
    QVERIFY(!installer.canOpenInstallerApp());
    QVERIFY(opener_.urls.isEmpty());
}

void TestLiveContainer::sharedAppGetsOnlyThePage()
{
    LiveContainerInstaller::Setup shared = setup(LiveContainerMode::Normal);
    shared.documents = folder_->filePath("group/LiveContainer/Data/Application/1A2B/Documents");
    LiveContainerInstaller installer(shared, opener_.function());
    QCOMPARE(installer.support().way, InstallWay::Manual);
    QCOMPARE(installer.support().reason, ManualReason::SharedInLiveContainer);
    QSignalSpy spy(&installer, &AppInstaller::finished);
    installer.install(package("new version\n"), sum("new version\n"));
    QCOMPARE(result(spy).kind, InstallResult::Kind::Failed);
    QVERIFY(!QDir(shared.documents).exists());
    QVERIFY(opener_.urls.isEmpty());
}

void TestLiveContainer::discardingDeletesTheCopy()
{
    LiveContainerInstaller installer(setup(LiveContainerMode::Normal), opener_.function());
    QSignalSpy spy(&installer, &AppInstaller::finished);
    installer.install(package("new version\n"), sum("new version\n"));
    QCOMPARE(result(spy).kind, InstallResult::Kind::ManualSteps);
    QVERIFY(!QDir(documents_).isEmpty());
    installer.discardCopies();
    QVERIFY(QDir(documents_).isEmpty());
    QVERIFY(!installer.canOpenInstallerApp());
}

QTEST_GUILESS_MAIN(TestLiveContainer)
#include "tst_live_container.moc"
