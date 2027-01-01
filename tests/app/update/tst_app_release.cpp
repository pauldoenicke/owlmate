// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/app_release.h"
#include "update/app_version.h"

#include <QTest>

// Which release of the app is offered, and which of its files
class TestAppRelease : public QObject
{
    Q_OBJECT

private slots:
    void comparesVersions_data();
    void comparesVersions();
    void offersOnlyNewerFinalReleases();
    void choosesTheFileOfTheSystem();
    void linksToTheReleasePage();
};

void TestAppRelease::comparesVersions_data()
{
    QTest::addColumn<QString>("version");
    QTest::addColumn<QString>("than");
    QTest::addColumn<bool>("newer");
    QTest::newRow("patch") << "0.1.1" << "0.1.0" << true;
    QTest::newRow("minor") << "0.2.0" << "0.1.9" << true;
    QTest::newRow("major") << "1.0.0" << "0.99.99" << true;
    QTest::newRow("numbers, not text") << "0.10.0" << "0.9.0" << true;
    QTest::newRow("equal") << "0.1.0" << "0.1.0" << false;
    QTest::newRow("older") << "0.1.0" << "0.2.0" << false;
    QTest::newRow("final after pre-release") << "1.0.0" << "1.0.0-rc.1" << true;
    QTest::newRow("pre-release before final") << "1.0.0-rc.1" << "1.0.0" << false;
    QTest::newRow("pre-release of a newer one") << "1.1.0-rc.1" << "1.0.0" << true;
    QTest::newRow("pre-release numbers") << "1.0.0-rc.10" << "1.0.0-rc.9" << true;
    QTest::newRow("numbers before words") << "1.0.0-rc" << "1.0.0-1" << true;
    QTest::newRow("more parts") << "1.0.0-alpha.1" << "1.0.0-alpha" << true;
    QTest::newRow("build data does not count") << "1.0.0+2" << "1.0.0+1" << false;
    QTest::newRow("no version") << "neu" << "0.1.0" << false;
    QTest::newRow("leading zero") << "01.0.0" << "0.1.0" << false;
    QTest::newRow("two parts") << "1.0" << "0.1.0" << false;
    QTest::newRow("running no version") << "1.0.0" << "" << false;
}

void TestAppRelease::comparesVersions()
{
    QFETCH(QString, version);
    QFETCH(QString, than);
    QFETCH(bool, newer);
    QCOMPARE(isNewerAppVersion(version, than), newer);
}

namespace {

GitHubRelease release(const QString &tag, bool final = true)
{
    const QString version = tag.sliced(1);
    return {tag, !final, !final, QStringLiteral("Neu in ") + version,
            {{appFileName(version, QStringLiteral("linux-x86_64.AppImage")), 100, {}},
             {appFileName(version, QStringLiteral("windows-x64.exe")), 200, {}},
             {kChecksumsName, 10, {}},
             {kSignatureName, 72, {}}}};
}

} // namespace

void TestAppRelease::offersOnlyNewerFinalReleases()
{
    const QString end = QStringLiteral("linux-x86_64.AppImage");
    GitHubRelease draft = release("v0.9.0");
    draft.draft = true;
    GitHubRelease preview = release("v0.8.0");
    preview.prerelease = true;
    const QList<GitHubRelease> releases{draft, preview, release("v0.3.0"), release("v0.4.0"), release("v0.1.0"), release("0.7.0"),
                                        release("vneu")};
    const std::optional<AppRelease> newest = newestAppRelease(releases, QStringLiteral("0.2.0"), end);
    QVERIFY(newest);
    QCOMPARE(newest->version, "0.4.0");
    QCOMPARE(newest->tag, "v0.4.0");
    QCOMPARE(newest->notes, "Neu in 0.4.0");
    QVERIFY(!newestAppRelease(releases, QStringLiteral("0.4.0"), end));
    QVERIFY(!newestAppRelease(releases, QStringLiteral("0.5.0"), end));
    QVERIFY(!newestAppRelease({draft, preview}, QStringLiteral("0.1.0"), end));
    QVERIFY(!newestAppRelease({}, QStringLiteral("0.1.0"), end));
}

void TestAppRelease::choosesTheFileOfTheSystem()
{
    const QList<GitHubRelease> releases{release("v0.2.0")};
    const auto linux = newestAppRelease(releases, QStringLiteral("0.1.0"), QStringLiteral("linux-x86_64.AppImage"));
    QCOMPARE(linux->file->name, "OwlMate-0.2.0-linux-x86_64.AppImage");
    QCOMPARE(linux->file->size, 100);
    QCOMPARE(linux->checksums->name, kChecksumsName);
    QCOMPARE(linux->signature->name, kSignatureName);
    QCOMPARE(newestAppRelease(releases, QStringLiteral("0.1.0"), QStringLiteral("windows-x64.exe"))->file->size, 200);
    // Offered anyway, with a link, but without anything to install
    QVERIFY(!newestAppRelease(releases, QStringLiteral("0.1.0"), QStringLiteral("android-arm64.apk"))->file);
    QVERIFY(!newestAppRelease(releases, QStringLiteral("0.1.0"), QString())->file);
#if defined(Q_OS_LINUX) && defined(Q_PROCESSOR_X86_64) && !defined(Q_OS_ANDROID)
    QCOMPARE(appFileEnd(), "linux-x86_64.AppImage");
#endif
}

void TestAppRelease::linksToTheReleasePage()
{
    QCOMPARE(appReleasePage(QStringLiteral("v0.2.0")), QUrl("https://github.com/pauldoenicke/owlmate/releases/tag/v0.2.0"));
    QCOMPARE(appReleasePage(QStringLiteral("v1.0.0-rc.1")), QUrl("https://github.com/pauldoenicke/owlmate/releases/tag/v1.0.0-rc.1"));
    for (const char *tag : {"", "../../evil", "v0.2.0?x=1", "v0.2.0/../.."})
        QCOMPARE(appReleasePage(QString::fromLatin1(tag)), QUrl("https://github.com/pauldoenicke/owlmate/releases"));
}

QTEST_GUILESS_MAIN(TestAppRelease)
#include "tst_app_release.moc"
