// SPDX-License-Identifier: GPL-3.0-or-later
#include "analysis/game_analysis.h"
#include "app_window.h"
#include "fake_app_github.h"
#include "fake_installer.h"
#include "update/app_updates.h"

#include <QDir>
#include <QSignalSpy>

// What the app does with new versions of itself, as the window shows it: when it asks GitHub, what it offers, and
// that nothing is installed without a click, a signature or during a game against a friend
class TestAppUpdates : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void asksBeforeLookingByItself();
    void looksOnceADay();
    void quietSearchLeavesANotice();
    void loadsChecksAndInstallsOnAClick();
    void failedInstallationKeepsTheDownload();
    void refusesUnsignedReleases();
    void showsOnlyThePageWhereNothingCanBeInstalled();
    void reportsOffline();
    void stopsWhenAGameAgainstAFriendBegins();
    void installsNothingDuringAGameAgainstAFriend();
    void doesNotQuitWhenAGameBeginsDuringTheInstallation();
    void searchesNotWhileADownloadWaits();
    void alwaysEndsTheInstallation();
    void searchesNotAfterTheInstallation();
    void discardsTheDownload();
    void staysUsableAfterTheSystemGotTheFile_data();
    void staysUsableAfterTheSystemGotTheFile();

private:
    AppUpdates *updates() { return app_->singleton<AppUpdates>("AppUpdates"); }
    GameAnalysis *analysis() { return app_->singleton<GameAnalysis>("GameAnalysis"); }
    // The test servers and a fake installer instead of GitHub and the system
    FakeInstaller *connect(InstallSupport support = {InstallWay::Replace, ManualReason::None, QStringLiteral("/Programme/OwlMate.AppImage")});
    void searchAndLoad();

    std::unique_ptr<FakeAppGitHub> github_;
    std::unique_ptr<QTemporaryDir> folder_;
    std::unique_ptr<AppWindow> app_;
};

void TestAppUpdates::init()
{
    QSettings().clear();
    github_ = std::make_unique<FakeAppGitHub>();
    folder_ = std::make_unique<QTemporaryDir>();
    app_ = std::make_unique<AppWindow>();
    QVERIFY(app_->window());
}

void TestAppUpdates::cleanup()
{
    QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join(u'\n')));
    app_.reset();
    github_.reset();
}

FakeInstaller *TestAppUpdates::connect(InstallSupport support)
{
    updates()->setSource(github_->settings(folder_->filePath("app-update")));
    auto *installer = new FakeInstaller(support);
    updates()->setInstaller(installer);
    return installer;
}

void TestAppUpdates::searchAndLoad()
{
    updates()->check();
    QTRY_COMPARE(updates()->offered(), "0.2.0");
    QVERIFY(updates()->canDownload());
    updates()->download();
    QTRY_COMPARE(updates()->state(), AppUpdates::Ready);
    QVERIFY(updates()->isReadyToInstall());
}

void TestAppUpdates::asksBeforeLookingByItself()
{
    github_->add({.version = "0.2.0"});
    connect();
    QVERIFY(updates()->asksForChecks());
    QVERIFY(!updates()->checksDaily());
    // Without an answer the app never contacts GitHub by itself.
    updates()->checkIfDue();
    emit updates()->dailyCheck().woken();
    QTest::qWait(50);
    QCOMPARE(github_->requests(), 0);
    QCOMPARE(updates()->text(), "OwlMate hat noch nicht nach einer neuen Version gesucht.");
    // Nor after a no
    updates()->setChecksDaily(false);
    QVERIFY(!updates()->asksForChecks());
    emit updates()->dailyCheck().woken();
    QTest::qWait(50);
    QCOMPARE(github_->requests(), 0);
    // A yes looks at once.
    updates()->setChecksDaily(true);
    QTRY_COMPARE(github_->searches(), 1);
    QTRY_COMPARE(updates()->offered(), "0.2.0");
    QCOMPARE(QSettings().value("appUpdate/checksDaily"), true);
    // The question of Stockfish is separate.
    QVERIFY(!QSettings().contains("stockfish/checksDaily"));
}

void TestAppUpdates::looksOnceADay()
{
    QDateTime now(QDate(2027, 3, 1), QTime(9, 0), QTimeZone::UTC);
    updates()->dailyCheck().setClock([&now] { return now; });
    connect();
    updates()->setChecksDaily(true);
    QTRY_COMPARE(github_->searches(), 1);
    QTRY_VERIFY(!updates()->isBusy());
    QVERIFY(updates()->lastCheckText().startsWith("Zuletzt gesucht am 1. März 2027 um "));
    QCOMPARE(updates()->text(), "Du hast die neueste Version, OwlMate " + updates()->current() + ".");
    now = now.addSecs(12 * 3600);
    emit updates()->dailyCheck().woken();
    QTest::qWait(50);
    QCOMPARE(github_->searches(), 1);
    now = now.addSecs(13 * 3600);
    emit updates()->dailyCheck().woken();
    QTRY_COMPARE(github_->searches(), 2);
    // Asked for by the user, at any time
    QTRY_VERIFY(!updates()->isBusy());
    updates()->check();
    QTRY_COMPARE(github_->searches(), 3);
}

void TestAppUpdates::quietSearchLeavesANotice()
{
    github_->add({.version = "0.2.0"});
    connect();
    // Answered before, as at a later start of the app
    updates()->dailyCheck().setEnabled(true);
    emit updates()->dailyCheck().woken();
    QTRY_COMPARE(updates()->notice(), "OwlMate 0.2.0 ist verfügbar.");
    // Nobody waited for it, so it is not shown as busy.
    QCOMPARE(updates()->state(), AppUpdates::Idle);
    QQuickItem *notice = app_->itemWithText("OwlMate 0.2.0 ist verfügbar.");
    QVERIFY(notice);
    QVERIFY(notice->isVisible());
    updates()->dismissNotice();
    QVERIFY(updates()->notice().isEmpty());
    // Also after the next search, until there is a newer version
    QDateTime later = QDateTime::currentDateTimeUtc().addDays(2);
    updates()->dailyCheck().setClock([&later] { return later; });
    emit updates()->dailyCheck().woken();
    QTRY_COMPARE(github_->searches(), 2);
    QTRY_VERIFY(!updates()->isBusy());
    QVERIFY(updates()->notice().isEmpty());
    github_->add({.version = "0.3.0"});
    later = later.addDays(2);
    emit updates()->dailyCheck().woken();
    QTRY_COMPARE(updates()->notice(), "OwlMate 0.3.0 ist verfügbar.");
}

void TestAppUpdates::loadsChecksAndInstallsOnAClick()
{
    github_->add({.version = "0.2.0", .notes = "## Neu\n- Updates der App"});
    FakeInstaller *installer = connect();
    updates()->check();
    QCOMPARE(updates()->state(), AppUpdates::Checking);
    QVERIFY(updates()->isWaitedFor());
    QTRY_COMPARE(updates()->offered(), "0.2.0");
    QCOMPARE(updates()->state(), AppUpdates::Idle);
    QCOMPARE(updates()->notes(), "## Neu\n- Updates der App");
    QCOMPARE(updates()->offeredSize(), "0 MB");
    QCOMPARE(updates()->page(), QUrl("https://github.com/pauldoenicke/owlmate/releases/tag/v0.2.0"));
    QCOMPARE(updates()->installText(), "Installieren und neu starten");
    QVERIFY(updates()->notice().isEmpty());
    // Loading is not installing.
    updates()->download();
    QTRY_COMPARE(updates()->state(), AppUpdates::Ready);
    QCOMPARE(updates()->text(), "OwlMate 0.2.0 ist geladen, Signatur und Prüfsumme stimmen.");
    QVERIFY(installer->files.isEmpty());
    QSignalSpy ended(updates(), &AppUpdates::installEnded);
    updates()->install();
    QCOMPARE(updates()->state(), AppUpdates::Installing);
    QTRY_COMPARE(ended.size(), 1);
    QCOMPARE(ended.first().first(), true);
    QCOMPARE(installer->files, QStringList{folder_->filePath("app-update/OwlMate-0.2.0-linux-x86_64.AppImage")});
    QCOMPARE(installer->sums.first(), QCryptographicHash::hash("new version\n", QCryptographicHash::Sha256));
}

void TestAppUpdates::failedInstallationKeepsTheDownload()
{
    github_->add({.version = "0.2.0"});
    FakeInstaller *installer = connect();
    installer->result = {InstallResult::Kind::Failed, {UpdateError::Code::StartFailed}};
    searchAndLoad();
    QSignalSpy ended(updates(), &AppUpdates::installEnded);
    updates()->install();
    QTRY_COMPARE(ended.size(), 1);
    QCOMPARE(ended.first().first(), false);
    QCOMPARE(updates()->state(), AppUpdates::Failed);
    QCOMPARE(updates()->text(), "OwlMate 0.2.0 ist nicht gestartet. Deine bisherige Version bleibt, du kannst sie weiter verwenden.");
    // Once more, without a new download
    QVERIFY(updates()->isReadyToInstall());
    const int downloads = github_->downloads("AppImage");
    installer->result = {InstallResult::Kind::Quit};
    updates()->install();
    QTRY_COMPARE(ended.size(), 2);
    QCOMPARE(ended.last().first(), true);
    QCOMPARE(github_->downloads("AppImage"), downloads);
}

void TestAppUpdates::refusesUnsignedReleases()
{
    // Published, but not signed yet: not offered
    github_->add({.version = "0.2.0", .withSignature = false});
    FakeInstaller *installer = connect();
    updates()->check();
    QTRY_COMPARE(github_->searches(), 1);
    QTRY_VERIFY(!updates()->isBusy());
    QVERIFY(updates()->offered().isEmpty());
    QCOMPARE(updates()->text(), "Du hast die neueste Version, OwlMate " + updates()->current() + ".");
    // Listed, but the file is gone
    github_->add({.version = "0.3.0"});
    github_->files.remove("v0.3.0/" + kSignatureName);
    updates()->check();
    QTRY_COMPARE(updates()->offered(), "0.3.0");
    updates()->download();
    QTRY_COMPARE(updates()->state(), AppUpdates::Failed);
    QVERIFY2(updates()->text().startsWith("OwlMate 0.3.0 ist noch nicht signiert. Ohne Signatur installiert OwlMate nichts."),
             qPrintable(updates()->text()));
    QVERIFY(!updates()->isReadyToInstall());
    updates()->install();
    QVERIFY(installer->files.isEmpty());
    QCOMPARE(github_->downloads("AppImage"), 0);
}

void TestAppUpdates::showsOnlyThePageWhereNothingCanBeInstalled()
{
    github_->add({.version = "0.2.0"});
    connect({InstallWay::Manual, ManualReason::NotPossible});
    updates()->check();
    QTRY_COMPARE(updates()->offered(), "0.2.0");
    QVERIFY(!updates()->canDownload());
    QVERIFY(updates()->manualText().startsWith("Auf diesem Gerät kann sich OwlMate nicht selbst aktualisieren."));
    updates()->download();
    QTest::qWait(50);
    QCOMPARE(github_->storage.requests.size(), 0);

    connect({InstallWay::Manual, ManualReason::NoWritePermission, QStringLiteral("/opt/OwlMate.AppImage")});
    QVERIFY(updates()->manualText().startsWith("OwlMate darf „/opt/OwlMate.AppImage“ nicht ersetzen."));
}

void TestAppUpdates::reportsOffline()
{
    connect();
    github_->site.stop();
    // Nobody waits for a quiet search, so it leaves no message and does not count.
    updates()->dailyCheck().setEnabled(true);
    emit updates()->dailyCheck().woken();
    QTRY_VERIFY(!updates()->isBusy());
    QCOMPARE(updates()->state(), AppUpdates::Idle);
    QVERIFY(!updates()->dailyCheck().last().isValid());
    updates()->check();
    QTRY_COMPARE(updates()->state(), AppUpdates::Failed);
    QCOMPARE(updates()->text(), "GitHub ist nicht erreichbar. Prüfe die Internetverbindung und versuche es noch einmal.");
}

void TestAppUpdates::stopsWhenAGameAgainstAFriendBegins()
{
    github_->add({.version = "0.2.0", .file = QByteArray(300'000, 'n')});
    bool stall = true;
    github_->storageAnswer = [&](const TestRequest &request) {
        TestResponse response = github_->part(request);
        if (request.path.contains(u"AppImage") && stall) {
            response.body.truncate(100'000);
            response.stalls = true;
        }
        return response;
    };
    connect();
    updates()->check();
    QTRY_COMPARE(updates()->offered(), "0.2.0");
    updates()->download();
    QTRY_VERIFY(updates()->progress() > 0.3);
    QCOMPARE(updates()->state(), AppUpdates::Downloading);
    analysis()->setLocked(true);
    QCOMPARE(updates()->state(), AppUpdates::Failed);
    QVERIFY(!updates()->isBusy());
    QCOMPARE(updates()->text(), "Während einer Partie gegen einen Freund oder einer Präsentation lädt und installiert OwlMate keine neue Version.");
    QVERIFY(updates()->isBlocked());
    QVERIFY(!updates()->canDownload());
    // Neither search nor download while it lasts
    const int requests = github_->requests();
    updates()->check();
    updates()->download();
    updates()->setChecksDaily(true);
    QTest::qWait(50);
    QCOMPARE(github_->requests(), requests);

    // Afterwards it goes on where it stopped.
    analysis()->setLocked(false);
    QVERIFY(updates()->canDownload());
    QCOMPARE(updates()->downloadedSize(), "0 MB");
    stall = false;
    updates()->download();
    QTRY_COMPARE(updates()->state(), AppUpdates::Ready);
    QCOMPARE(github_->storage.requests.last().headers.value("range"), "bytes=100000-");
}

void TestAppUpdates::installsNothingDuringAGameAgainstAFriend()
{
    github_->add({.version = "0.2.0"});
    FakeInstaller *installer = connect();
    searchAndLoad();
    analysis()->setLocked(true);
    QSignalSpy ended(updates(), &AppUpdates::installEnded);
    updates()->install();
    QCOMPARE(ended.size(), 1);
    QCOMPARE(ended.first().first(), false);
    QVERIFY(installer->files.isEmpty());
    QCOMPARE(updates()->state(), AppUpdates::Failed);
    // Afterwards the download is still there.
    analysis()->setLocked(false);
    QVERIFY(updates()->isReadyToInstall());
    updates()->install();
    QTRY_COMPARE(ended.size(), 2);
    QCOMPARE(installer->files.size(), 1);
}

void TestAppUpdates::doesNotQuitWhenAGameBeginsDuringTheInstallation()
{
    github_->add({.version = "0.2.0"});
    FakeInstaller *installer = connect();
    installer->answers = false;
    searchAndLoad();
    QSignalSpy ended(updates(), &AppUpdates::installEnded);
    updates()->install();
    QCOMPARE(updates()->state(), AppUpdates::Installing);
    QVERIFY(!installer->lockedNow());
    // A friend joins while the new version is copied or starts. The installer asks before every step.
    analysis()->setLocked(true);
    QVERIFY(installer->lockedNow());
    emit installer->finished({InstallResult::Kind::Quit});
    QCOMPARE(ended.size(), 1);
    QCOMPARE(ended.first().first(), false);
    QCOMPARE(updates()->state(), AppUpdates::Installed);
    QVERIFY2(updates()->text().contains("nach der Partie"), qPrintable(updates()->text()));
}

void TestAppUpdates::searchesNotWhileADownloadWaits()
{
    github_->add({.version = "0.2.0"});
    connect();
    searchAndLoad();
    // For example the daily search, while the question about unsaved games is open
    const int searches = github_->searches();
    updates()->check();
    QTest::qWait(50);
    QCOMPARE(github_->searches(), searches);
    QVERIFY(updates()->isReadyToInstall());
    QCOMPARE(updates()->state(), AppUpdates::Ready);
    QSignalSpy ended(updates(), &AppUpdates::installEnded);
    updates()->install();
    QTRY_COMPARE(ended.size(), 1);
    QCOMPARE(ended.first().first(), true);
}

void TestAppUpdates::alwaysEndsTheInstallation()
{
    // Nothing to install, but the app waits for the answer.
    connect();
    QSignalSpy ended(updates(), &AppUpdates::installEnded);
    updates()->install();
    QCOMPARE(ended.size(), 1);
    QCOMPARE(ended.first().first(), false);
}

void TestAppUpdates::searchesNotAfterTheInstallation()
{
    // The new version runs in its own window, and this one stays for the game. A search would offer that version.
    github_->add({.version = "0.2.0"});
    FakeInstaller *installer = connect();
    installer->answers = false;
    searchAndLoad();
    updates()->install();
    analysis()->setLocked(true);
    emit installer->finished({InstallResult::Kind::Quit});
    analysis()->setLocked(false);
    QCOMPARE(updates()->state(), AppUpdates::Installed);
    const int searches = github_->searches();
    updates()->check();
    QTest::qWait(50);
    QCOMPARE(github_->searches(), searches);
    QCOMPARE(updates()->state(), AppUpdates::Installed);
    QVERIFY(!updates()->canDiscard());
}

void TestAppUpdates::discardsTheDownload()
{
    github_->add({.version = "0.2.0"});
    connect();
    searchAndLoad();
    QVERIFY(updates()->canDiscard());
    // Not during a game against a friend, as everything else here
    analysis()->setLocked(true);
    QVERIFY(!updates()->canDiscard());
    updates()->discard();
    QVERIFY(updates()->isReadyToInstall());
    analysis()->setLocked(false);
    QVERIFY(updates()->canDiscard());
    // With the lock of this window, which Windows does not hide as other systems hide names with a dot
    const QDir folder(folder_->filePath("app-update"));
    QCOMPARE(folder.entryList(QDir::Files | QDir::Hidden).size(), 2);
    updates()->discard();
    QCOMPARE(updates()->state(), AppUpdates::Idle);
    QVERIFY(!updates()->isReadyToInstall());
    QVERIFY(!updates()->canDiscard());
    QCOMPARE(folder.entryList(QDir::Files | QDir::Hidden), QStringList());
    // A newer release can be found and loaded again.
    github_->add({.version = "0.3.0"});
    updates()->check();
    QTRY_COMPARE(updates()->offered(), "0.3.0");
    updates()->download();
    QTRY_COMPARE(updates()->state(), AppUpdates::Ready);
    QVERIFY(updates()->isReadyToInstall());
}

void TestAppUpdates::staysUsableAfterTheSystemGotTheFile_data()
{
    QTest::addColumn<int>("kind");
    // The user cancels the question of Android, or closes the .dmg without copying the app.
    QTest::newRow("Android") << static_cast<int>(InstallResult::Kind::HandedOver);
    QTest::newRow("macOS") << static_cast<int>(InstallResult::Kind::ManualSteps);
}

void TestAppUpdates::staysUsableAfterTheSystemGotTheFile()
{
    QFETCH(int, kind);
    github_->add({.version = "0.2.0"});
    FakeInstaller *installer = connect();
    installer->result = {static_cast<InstallResult::Kind>(kind)};
    searchAndLoad();
    QSignalSpy ended(updates(), &AppUpdates::installEnded);
    updates()->install();
    QTRY_COMPARE(ended.size(), 1);
    QCOMPARE(ended.first().first(), false);
    QCOMPARE(updates()->state(), AppUpdates::Installed);
    // Once more, as nothing has been installed
    QVERIFY(updates()->isReadyToInstall());
    updates()->install();
    QTRY_COMPARE(installer->files.size(), 2);
    QTRY_COMPARE(ended.size(), 2);
    // Or away with it, and a search
    QVERIFY(updates()->canDiscard());
    updates()->discard();
    QCOMPARE(updates()->state(), AppUpdates::Idle);
    const int searches = github_->searches();
    updates()->check();
    QTRY_COMPARE(github_->searches(), searches + 1);
}

int main(int argc, char **argv)
{
    return runAppTest<TestAppUpdates>(argc, argv);
}
#include "tst_app_updates.moc"
