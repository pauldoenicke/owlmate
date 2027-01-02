// SPDX-License-Identifier: GPL-3.0-or-later
#include "fake_app_github.h"
#include "update/app_update_error_text.h"
#include "update/app_updater.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QTest>

// Search, download and check of new versions of the app, with local servers in place of GitHub
class TestAppUpdater : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void findsTheNewestRelease();
    void findsNothingNewer();
    void refusesUnreadableLists();
    void reportsOffline();
    void refusesForeignHosts();
    void loadsAndChecksTheFile();
    void continuesAnInterruptedDownload();
    void refusesAWrongChecksum();
    void refusesAWrongDigestOfGitHub();
    void refusesWithoutChecksums();
    void refusesWithoutSignature();
    void refusesAnInvalidSignature();
    void refusesASignatureOfAnotherKey();
    void refusesWithoutCompiledKey();
    void refusesMissingFiles();
    void refusesTooLargeFiles();
    void refusesFilesLargerThanAnnounced();
    void needsSpace();
    void needsWritePermission();
    void canBeCancelledDuringTheDownload();
    void offersOnlySignedReleases();
    void keepsTheDownloadOfAnotherWindow();
    void ignoresALockOnPhones();

private:
    std::optional<AppRelease> search(AppUpdater &updater);
    std::optional<UpdateError> download(AppUpdater &updater, const AppRelease &release);
    // A search and the download of the newest release
    std::optional<UpdateError> searchAndDownload(const std::function<void(AppUpdateSettings &)> &change = {});

    std::unique_ptr<FakeAppGitHub> github_;
    std::unique_ptr<QTemporaryDir> folder_;
    QString path_;
};

void TestAppUpdater::init()
{
    github_ = std::make_unique<FakeAppGitHub>();
    folder_ = std::make_unique<QTemporaryDir>();
    path_ = folder_->filePath(QStringLiteral("app-update"));
}

void TestAppUpdater::cleanup()
{
    github_.reset();
    QFile::setPermissions(folder_->path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    folder_.reset();
}

std::optional<AppRelease> TestAppUpdater::search(AppUpdater &updater)
{
    QSignalSpy checked(&updater, &AppUpdater::checked);
    QSignalSpy failed(&updater, &AppUpdater::failed);
    updater.check();
    [&] { QTRY_VERIFY_WITH_TIMEOUT(checked.size() + failed.size() == 1, 20'000); }();
    if (!failed.isEmpty())
        qWarning() << "search failed" << failed.first().first().value<UpdateError>().details;
    return checked.isEmpty() ? std::nullopt : checked.first().first().value<std::optional<AppRelease>>();
}

std::optional<UpdateError> TestAppUpdater::download(AppUpdater &updater, const AppRelease &release)
{
    QSignalSpy ready(&updater, &AppUpdater::ready);
    QSignalSpy failed(&updater, &AppUpdater::failed);
    updater.download(release);
    // Every error arrives after the call returns.
    if (ready.size() + failed.size() != 0)
        return UpdateError{UpdateError::Code::Busy, QStringLiteral("too early")};
    [&] { QTRY_VERIFY_WITH_TIMEOUT(ready.size() + failed.size() == 1, 20'000); }();
    if (!failed.isEmpty())
        return failed.first().first().value<UpdateError>();
    return std::nullopt;
}

std::optional<UpdateError> TestAppUpdater::searchAndDownload(const std::function<void(AppUpdateSettings &)> &change)
{
    AppUpdateSettings settings = github_->settings(path_);
    if (change)
        change(settings);
    AppUpdater updater(settings);
    const std::optional<AppRelease> newest = search(updater);
    if (!newest)
        return UpdateError{UpdateError::Code::Busy, QStringLiteral("no release found")};
    return download(updater, *newest);
}

void TestAppUpdater::findsTheNewestRelease()
{
    github_->add({.version = "0.1.0"});
    github_->add({.version = "0.3.0"});
    github_->add({.version = "0.2.0"});
    github_->add({.version = "0.5.0", .draft = true});
    github_->add({.version = "0.4.0", .prerelease = true});
    AppUpdater updater(github_->settings(path_));
    const std::optional<AppRelease> newest = search(updater);
    QVERIFY(newest);
    QCOMPARE(newest->version, "0.3.0");
    QCOMPARE(newest->notes, "Neu: Updates der App");
    QCOMPARE(newest->file->name, "OwlMate-0.3.0-linux-x86_64.AppImage");
    QCOMPARE(newest->file->size, 12);
    QCOMPARE(updater.state(), AppUpdater::State::Idle);
    QCOMPARE(github_->searches(), 1);
    // Only the list, nothing else
    QCOMPARE(github_->requests(), 1);
}

void TestAppUpdater::findsNothingNewer()
{
    github_->add({.version = "0.1.0"});
    github_->add({.version = "0.0.9"});
    github_->add({.version = "0.2.0", .draft = true});
    AppUpdater updater(github_->settings(path_));
    QSignalSpy checked(&updater, &AppUpdater::checked);
    updater.check();
    QTRY_COMPARE(checked.size(), 1);
    QVERIFY(!checked.first().first().value<std::optional<AppRelease>>());
}

void TestAppUpdater::refusesUnreadableLists()
{
    for (const QByteArray &answer : {QByteArray("<html>"), QByteArray(R"({"message":"API rate limit"})")}) {
        github_->listAnswer = TestResponse{.body = answer};
        AppUpdater updater(github_->settings(path_));
        QSignalSpy failed(&updater, &AppUpdater::failed);
        updater.check();
        QTRY_COMPARE(failed.size(), 1);
        QCOMPARE(failed.first().first().value<UpdateError>().code, UpdateError::Code::InvalidAnswer);
    }
    // Larger than any list of releases
    github_->listAnswer = TestResponse{.body = QByteArray(5000, ' ') + "[]"};
    AppUpdateSettings settings = github_->settings(path_);
    settings.maxListBytes = 1000;
    AppUpdater updater(settings);
    QSignalSpy failed(&updater, &AppUpdater::failed);
    updater.check();
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().first().value<UpdateError>().code, UpdateError::Code::InvalidAnswer);
}

void TestAppUpdater::reportsOffline()
{
    github_->site.stop();
    AppUpdater updater(github_->settings(path_));
    QSignalSpy failed(&updater, &AppUpdater::failed);
    updater.check();
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().first().value<UpdateError>().code, UpdateError::Code::NoConnection);
    QCOMPARE(updater.state(), AppUpdater::State::Idle);
}

void TestAppUpdater::refusesForeignHosts()
{
    github_->add({.version = "0.2.0"});
    // Another server than the storage of GitHub
    TestServer foreign([](const TestRequest &) { return TestResponse{.body = "evil"}; });
    github_->redirect = foreign.url();
    const std::optional<UpdateError> error = searchAndDownload();
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::RedirectRefused);
    QVERIFY(foreign.requests.isEmpty());
    QVERIFY(!QFile::exists(path_ + "/OwlMate-0.2.0-linux-x86_64.AppImage"));
}

void TestAppUpdater::loadsAndChecksTheFile()
{
    github_->add({.version = "0.2.0"});
    AppUpdater updater(github_->settings(path_));
    QSignalSpy progressed(&updater, &AppUpdater::progressed);
    const std::optional<AppRelease> newest = search(updater);
    QVERIFY(newest);
    QCOMPARE(download(updater, *newest), std::nullopt);
    QCOMPARE(updater.state(), AppUpdater::State::Ready);
    QCOMPARE(updater.file(), path_ + "/OwlMate-0.2.0-linux-x86_64.AppImage");
    QFile file(updater.file());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), "new version\n");
    QCOMPARE(updater.fileChecksum(), QCryptographicHash::hash("new version\n", QCryptographicHash::Sha256));
    QVERIFY(!progressed.isEmpty());
    QCOMPARE(github_->downloads(kChecksumsName), 2); // also the signature
    QCOMPARE(github_->downloads(kSignatureName), 1);
    QVERIFY(!QFile::exists(updater.file() + ".part"));

    // A second download uses the file that is there.
    const int before = github_->downloads("AppImage");
    QCOMPARE(download(updater, *newest), std::nullopt);
    QCOMPARE(github_->downloads("AppImage"), before);
}

void TestAppUpdater::continuesAnInterruptedDownload()
{
    const QByteArray content = QByteArray(200'000, 'x');
    github_->add({.version = "0.2.0", .file = content});
    QVERIFY(QDir().mkpath(path_));
    QFile part(path_ + "/OwlMate-0.2.0-linux-x86_64.AppImage.part");
    QVERIFY(part.open(QIODevice::WriteOnly));
    part.write(content.first(150'000));
    part.close();
    // Left behind by an older version, removed
    QFile old(path_ + "/OwlMate-0.1.5-linux-x86_64.AppImage");
    QVERIFY(old.open(QIODevice::WriteOnly));
    old.close();

    AppUpdater updater(github_->settings(path_));
    const std::optional<AppRelease> newest = search(updater);
    QCOMPARE(updater.downloadedBytes(*newest), 150'000);
    QCOMPARE(download(updater, *newest), std::nullopt);
    QCOMPARE(github_->storage.requests.last().headers.value("range"), "bytes=150000-");
    QCOMPARE(QFileInfo(updater.file()).size(), content.size());
    QVERIFY(!old.exists());
}

void TestAppUpdater::refusesAWrongChecksum()
{
    github_->add({.version = "0.2.0", .fileSum = QByteArray(32, '\x01')});
    const std::optional<UpdateError> error = searchAndDownload();
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::WrongChecksum);
    // Nothing stays that could be installed.
    QCOMPARE(QDir(path_).entryList(QDir::Files).size(), 0);
}

void TestAppUpdater::refusesAWrongDigestOfGitHub()
{
    github_->add({.version = "0.2.0", .digest = QStringLiteral("sha256:") + QString(64, u'0')});
    const std::optional<UpdateError> error = searchAndDownload();
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::WrongChecksum);
    QCOMPARE(github_->downloads("AppImage"), 0);
}

void TestAppUpdater::refusesWithoutChecksums()
{
    github_->add({.version = "0.2.0", .withChecksums = false});
    // Not offered with a key, see offersOnlySignedReleases(), but refused also from an older list
    AppUpdater updater(github_->settings(path_));
    QVERIFY(!search(updater));
    AppUpdateSettings settings = github_->settings(path_);
    settings.publicKey.clear();
    AppUpdater withoutKey(settings);
    const std::optional<AppRelease> release = search(withoutKey);
    QVERIFY(release);
    const std::optional<UpdateError> error = download(updater, *release);
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::NoChecksum);
    QCOMPARE(github_->downloads("AppImage"), 0);

    // Listed, but not there
    init();
    github_->add({.version = "0.2.0"});
    github_->files.remove("v0.2.0/" + kChecksumsName);
    QCOMPARE(searchAndDownload()->code, UpdateError::Code::NoChecksum);
    QCOMPARE(github_->downloads("AppImage"), 0);

    // Without a line for the file
    init();
    github_->add({.version = "0.2.0"});
    github_->files.insert("v0.2.0/" + kChecksumsName, QByteArray(64, 'a') + "  other\n");
    github_->files.insert("v0.2.0/" + kSignatureName, github_->key.sign(QByteArray(64, 'a') + "  other\n"));
    QCOMPARE(searchAndDownload()->code, UpdateError::Code::NoChecksum);
    QCOMPARE(github_->downloads("AppImage"), 0);
}

void TestAppUpdater::refusesWithoutSignature()
{
    github_->add({.version = "0.2.0", .withSignature = false});
    AppUpdater updater(github_->settings(path_));
    // Not offered at all, see offersOnlySignedReleases(). But a release from an older list is refused as well.
    QVERIFY(!search(updater));
    AppUpdateSettings settings = github_->settings(path_);
    settings.publicKey.clear();
    AppUpdater withoutKey(settings);
    const std::optional<AppRelease> release = search(withoutKey);
    QVERIFY(release);
    const std::optional<UpdateError> error = download(updater, *release);
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::NoSignature);
    QCOMPARE(github_->downloads("AppImage"), 0);

    // Listed, but not there
    init();
    github_->add({.version = "0.2.0"});
    github_->files.remove("v0.2.0/" + kSignatureName);
    QCOMPARE(searchAndDownload()->code, UpdateError::Code::NoSignature);
    QCOMPARE(github_->downloads("AppImage"), 0);
}

void TestAppUpdater::refusesAnInvalidSignature()
{
    for (const QByteArray &signature : {QByteArray(72, 'x'), github_->key.sign("something else")}) {
        init();
        github_->add({.version = "0.2.0", .signature = signature});
        const std::optional<UpdateError> error = searchAndDownload();
        QVERIFY(error);
        QCOMPARE(error->code, UpdateError::Code::WrongSignature);
        QCOMPARE(github_->downloads("AppImage"), 0);
    }
    // An empty file counts as none.
    init();
    github_->add({.version = "0.2.0", .signature = QByteArray()});
    QCOMPARE(searchAndDownload()->code, UpdateError::Code::NoSignature);
}

void TestAppUpdater::refusesASignatureOfAnotherKey()
{
    const SigningKey other;
    github_->add({.version = "0.2.0", .signer = &other});
    const std::optional<UpdateError> error = searchAndDownload();
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::WrongSignature);
    QCOMPARE(github_->downloads("AppImage"), 0);
    // A key that cannot be read counts as none.
    QCOMPARE(searchAndDownload([](AppUpdateSettings &settings) { settings.publicKey = "-----BEGIN PUBLIC KEY-----\n"; })->code,
             UpdateError::Code::NoSigningKey);
}

void TestAppUpdater::refusesWithoutCompiledKey()
{
    github_->add({.version = "0.2.0"});
    const std::optional<UpdateError> error = searchAndDownload([](AppUpdateSettings &settings) { settings.publicKey.clear(); });
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::NoSigningKey);
    // Not even the checksums
    QCOMPARE(github_->storage.requests.size(), 0);
    // Either none in packaging/, or a public key, never a private one
    QVERIFY(compiledSigningKey().isEmpty() || compiledSigningKey().startsWith("-----BEGIN PUBLIC KEY-----"));
}

void TestAppUpdater::refusesMissingFiles()
{
    github_->add({.version = "0.2.0", .withFile = false});
    const std::optional<UpdateError> error = searchAndDownload();
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::NoFile);
    QCOMPARE(github_->storage.requests.size(), 0);
}

void TestAppUpdater::refusesTooLargeFiles()
{
    github_->add({.version = "0.2.0", .size = 700'000'000});
    const std::optional<UpdateError> error = searchAndDownload();
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::TooLarge);
    QCOMPARE(github_->storage.requests.size(), 0);
}

void TestAppUpdater::refusesFilesLargerThanAnnounced()
{
    github_->add({.version = "0.2.0", .file = QByteArray(100'000, 'y'), .size = 1000});
    const std::optional<UpdateError> error = searchAndDownload();
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::TooLarge);
    QCOMPARE(QDir(path_).entryList(QDir::Files).size(), 0);
}

void TestAppUpdater::needsSpace()
{
    github_->add({.version = "0.2.0"});
    const std::optional<UpdateError> error = searchAndDownload([](AppUpdateSettings &settings) {
        settings.freeBytes = [](const QString &) { return qint64(20); };
    });
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::NoSpace);
    QCOMPARE(github_->downloads("AppImage"), 0);
}

void TestAppUpdater::needsWritePermission()
{
    github_->add({.version = "0.2.0"});
    // A file where the folder should be, on every system
    {
        QFile file(path_);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }
    std::optional<UpdateError> error = searchAndDownload();
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::CannotWrite);
    QCOMPARE(github_->downloads("AppImage"), 0);
    QVERIFY(QFile::remove(path_));

#ifndef Q_OS_WIN
    // A folder without write permission. Windows has none to take away, QFile::setPermissions() only marks files as
    // read-only there.
    if (QFile(folder_->path()).permissions() == QFile::Permissions() || qEnvironmentVariable("USER") == u"root")
        QSKIP("Root may write everywhere");
    QVERIFY(QFile::setPermissions(folder_->path(), QFile::ReadOwner | QFile::ExeOwner));
    error = searchAndDownload();
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::CannotWrite);
    QCOMPARE(github_->downloads("AppImage"), 0);
#endif
}

void TestAppUpdater::canBeCancelledDuringTheDownload()
{
    const QByteArray content(300'000, 'z');
    github_->add({.version = "0.2.0", .file = content});
    // The file stops in the middle, until the test lets it go on.
    bool stall = true;
    github_->storageAnswer = [&](const TestRequest &request) {
        TestResponse response = github_->part(request);
        if (request.path.contains(u"AppImage") && stall) {
            response.body.truncate(100'000);
            response.stalls = true;
        }
        return response;
    };
    AppUpdater updater(github_->settings(path_));
    const std::optional<AppRelease> newest = search(updater);
    QSignalSpy progressed(&updater, &AppUpdater::progressed);
    QSignalSpy ready(&updater, &AppUpdater::ready);
    QSignalSpy failed(&updater, &AppUpdater::failed);
    updater.download(*newest);
    QTRY_VERIFY(!progressed.isEmpty());
    QCOMPARE(updater.state(), AppUpdater::State::Downloading);
    updater.cancel();
    QCOMPARE(updater.state(), AppUpdater::State::Idle);
    QTest::qWait(100);
    QVERIFY(ready.isEmpty());
    QVERIFY(failed.isEmpty());
    const qint64 loaded = updater.downloadedBytes(*newest);
    QCOMPARE(loaded, 100'000);
    QVERIFY(updater.file().isEmpty());

    // Continued later
    stall = false;
    QCOMPARE(download(updater, *newest), std::nullopt);
    QCOMPARE(QFileInfo(updater.file()).size(), content.size());
}

void TestAppUpdater::offersOnlySignedReleases()
{
    // Published, but not signed yet
    github_->add({.version = "0.2.0"});
    github_->add({.version = "0.3.0", .withSignature = false});
    AppUpdater updater(github_->settings(path_));
    const std::optional<AppRelease> newest = search(updater);
    QVERIFY(newest);
    QCOMPARE(newest->version, "0.2.0");
    // An app without a key only links to the page, so there the newest counts.
    AppUpdateSettings settings = github_->settings(path_);
    settings.publicKey.clear();
    AppUpdater withoutKey(settings);
    const std::optional<AppRelease> linked = search(withoutKey);
    QVERIFY(linked);
    QCOMPARE(linked->version, "0.3.0");
}

void TestAppUpdater::keepsTheDownloadOfAnotherWindow()
{
    github_->add({.version = "0.2.0"});
    auto first = std::make_unique<AppUpdater>(github_->settings(path_));
    const std::optional<AppRelease> older = search(*first);
    QVERIFY(older);
    QVERIFY(!download(*first, *older));
    const QString file = first->file();
    QVERIFY(QFile::exists(file));
    // A second window finds a newer version while the first one waits for the user.
    github_->add({.version = "0.3.0"});
    AppUpdater second(github_->settings(path_));
    const std::optional<AppRelease> newer = search(second);
    QVERIFY(newer);
    const std::optional<UpdateError> error = download(second, *newer);
    QVERIFY(error);
    QCOMPARE(error->code, UpdateError::Code::Busy);
    QVERIFY(appUpdateErrorText(*error, "0.3.0").contains("anderes Fenster"));
    QVERIFY(QFile::exists(file));
    QCOMPARE(first->file(), file);
    // Once the first one has ended, the folder is free again.
    first.reset();
    QVERIFY(!download(second, *newer));
    QVERIFY(QFile::exists(second.file()));
}

void TestAppUpdater::ignoresALockOnPhones()
{
    // Android has ended the app, and the number of its process now belongs to another app with the same program,
    // as zygote starts them all. Here this test itself plays that one.
    QVERIFY(QDir().mkpath(path_));
    QFile lock(path_ + "/.lock");
    QVERIFY(lock.open(QIODevice::WriteOnly));
    lock.write(QByteArray::number(QCoreApplication::applicationPid()) + '\n' + QCoreApplication::applicationName().toUtf8() + '\n'
               + QSysInfo::machineHostName().toUtf8() + '\n');
    lock.close();
    github_->add({.version = "0.2.0"});
    AppUpdateSettings settings = github_->settings(path_);
    settings.onlyOneWindow = true;
    AppUpdater updater(settings);
    const std::optional<AppRelease> release = search(updater);
    QVERIFY(release);
    const std::optional<UpdateError> error = download(updater, *release);
    QVERIFY2(!error, error ? qPrintable(error->details) : "");
    QVERIFY(QFile::exists(updater.file()));
}

QTEST_GUILESS_MAIN(TestAppUpdater)
#include "tst_app_updater.moc"
