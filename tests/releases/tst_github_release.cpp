// SPDX-License-Identifier: GPL-3.0-or-later
#include "releases/github_release.h"

#include <QTest>

// The list of releases, as the API of GitHub returns it
class TestGitHubRelease : public QObject
{
    Q_OBJECT

private slots:
    void readsEntries();
    void unclearEntriesArePreviews();
    void refusesOtherAnswers();
    void readsDigests();
};

void TestGitHubRelease::readsEntries()
{
    const std::optional<QList<GitHubRelease>> releases = readReleases(R"([
        {"tag_name":"v0.2.0","draft":false,"prerelease":false,"body":"Neu: Updates","assets":[
            {"name":"SHA256SUMS","size":389},{"name":"a.AppImage","size":-4,"digest":null},
            {"name":"b.apk","size":5,"digest":"sha256:)" + QByteArray(64, 'b') + R"("}]},
        5, null, "text",
        {"tag_name":"v0.1.0","draft":true,"prerelease":true}])");
    QVERIFY(releases);
    QCOMPARE(releases->size(), 2);
    const GitHubRelease &first = releases->constFirst();
    QCOMPARE(first.tag, "v0.2.0");
    QVERIFY(first.isFinal());
    QCOMPARE(first.notes, "Neu: Updates");
    QCOMPARE(first.assets.size(), 3);
    QCOMPARE(first.asset("SHA256SUMS")->size, 389);
    QCOMPARE(first.asset("a.AppImage")->size, 0);
    QCOMPARE(first.asset("b.apk")->sha256, QByteArray(32, '\xbb'));
    QVERIFY(!first.asset("c.dmg"));
    QVERIFY(!releases->at(1).isFinal());
}

void TestGitHubRelease::unclearEntriesArePreviews()
{
    const std::optional<QList<GitHubRelease>> releases =
        readReleases(R"([{"tag_name":"v1.0.0"},{"tag_name":"v1.0.0","draft":false},{"tag_name":"v1.0.0","prerelease":false}])");
    QVERIFY(releases);
    QCOMPARE(releases->size(), 3);
    for (const GitHubRelease &release : *releases)
        QVERIFY(!release.isFinal());
}

void TestGitHubRelease::refusesOtherAnswers()
{
    for (const char *text : {"", "{}", "null", "<html>", "[", R"({"message":"Not Found"})"})
        QVERIFY2(!readReleases(text), text);
    QCOMPARE(readReleases("[]")->size(), 0);
}

void TestGitHubRelease::readsDigests()
{
    const QByteArray sum(64, 'a');
    QCOMPARE(sha256FromDigest("sha256:" + sum), QByteArray(32, '\xaa'));
    for (const QByteArray &digest : {QByteArray(), "md5:" + sum, QByteArray("sha256:aaaa"), "sha256:zz" + sum.sliced(2), "sha256: " + sum,
                                     "SHA256:" + sum})
        QVERIFY2(sha256FromDigest(QString::fromLatin1(digest)).isEmpty(), digest.constData());
}

QTEST_GUILESS_MAIN(TestGitHubRelease)
#include "tst_github_release.moc"
