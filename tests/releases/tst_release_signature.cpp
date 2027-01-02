// SPDX-License-Identifier: GPL-3.0-or-later
#include "releases/release_signature.h"
#include "signing_keys.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <optional>

// Signatures of the checksums of a release, as the maintainer makes them with scripts/sign-release.sh
class TestReleaseSignature : public QObject
{
    Q_OBJECT

private slots:
    void acceptsTheRightSignature();
    void refusesAnotherText();
    void refusesAnotherKey();
    void refusesDamagedSignatures();
    void refusesUnusableKeys();
    void acceptsWhatOpenSslMakes();
    void keepsKeysOutOfEveryRepository();
    void signsOnlyWhatWasChecked();
};

namespace {

const QByteArray kSums = "4a5b  OwlMate-0.2.0-linux-x86_64.AppImage\n";

// The maintainer signs on Linux or macOS. Windows cannot start the scripts as programs.
constexpr bool kRunsShellScripts =
#ifdef Q_OS_WIN
    false;
#else
    true;
#endif

} // namespace

void TestReleaseSignature::acceptsTheRightSignature()
{
    const SigningKey key;
    QCOMPARE(checkSignature(kSums, key.sign(kSums), key.publicKey()), SignatureCheck::Valid);
    // With line breaks of Windows in the key
    QByteArray pem = key.publicKey();
    pem.replace("\n", "\r\n");
    QCOMPARE(checkSignature(kSums, key.sign(kSums), pem), SignatureCheck::Valid);
}

void TestReleaseSignature::refusesAnotherText()
{
    const SigningKey key;
    const QByteArray signature = key.sign(kSums);
    QByteArray changed = kSums;
    changed[0] = '5';
    QCOMPARE(checkSignature(changed, signature, key.publicKey()), SignatureCheck::Invalid);
    QCOMPARE(checkSignature(kSums + '\n', signature, key.publicKey()), SignatureCheck::Invalid);
    QCOMPARE(checkSignature({}, signature, key.publicKey()), SignatureCheck::Invalid);
}

void TestReleaseSignature::refusesAnotherKey()
{
    const SigningKey key;
    const SigningKey other;
    QCOMPARE(checkSignature(kSums, other.sign(kSums), key.publicKey()), SignatureCheck::Invalid);
}

void TestReleaseSignature::refusesDamagedSignatures()
{
    const SigningKey key;
    const QByteArray signature = key.sign(kSums);
    for (qsizetype i = 0; i < signature.size(); i += 7) {
        QByteArray damaged = signature;
        damaged[i] = static_cast<char>(damaged[i] ^ 0x01);
        QCOMPARE(checkSignature(kSums, damaged, key.publicKey()), SignatureCheck::Invalid);
    }
    for (const QByteArray &damaged : {QByteArray(), signature.chopped(1), signature + 'x', QByteArray(64, 'a'), signature.toBase64()})
        QCOMPARE(checkSignature(kSums, damaged, key.publicKey()), SignatureCheck::Invalid);
}

void TestReleaseSignature::refusesUnusableKeys()
{
    const SigningKey key;
    const QByteArray signature = key.sign(kSums);
    QByteArray noEnd = key.publicKey();
    noEnd.replace("-----END PUBLIC KEY-----", "");
    QByteArray otherCurve = key.publicKey();
    // Another curve in the header
    const QByteArray der = QByteArray::fromBase64(key.publicKey().split('\n').mid(1, 2).join());
    QByteArray changedDer = der;
    changedDer[22] = 0x08;
    otherCurve = "-----BEGIN PUBLIC KEY-----\n" + changedDer.toBase64() + "\n-----END PUBLIC KEY-----\n";
    for (const QByteArray &unusable : {QByteArray(), QByteArray("-----BEGIN PUBLIC KEY-----\n-----END PUBLIC KEY-----\n"), noEnd,
                                       QByteArray("-----BEGIN PUBLIC KEY-----\n%%%\n-----END PUBLIC KEY-----\n"), otherCurve,
                                       // A point that is not on the curve
                                       QByteArray("-----BEGIN PUBLIC KEY-----\n")
                                           + (der.first(27) + QByteArray(64, '\x01')).toBase64() + "\n-----END PUBLIC KEY-----\n"})
        QCOMPARE(checkSignature(kSums, signature, unusable), SignatureCheck::UnusableKey);
}

// What docs/building.md tells the maintainer to do: scripts/release-key.sh makes the key, and scripts/sign-release.sh
// signs with OpenSSL.
void TestReleaseSignature::acceptsWhatOpenSslMakes()
{
    if (!kRunsShellScripts)
        QSKIP("Needs a system that runs shell scripts");
    const QString openssl = QStandardPaths::findExecutable("openssl");
    if (openssl.isEmpty())
        QSKIP("Needs the program openssl");
    const QTemporaryDir folder;
    QProcess script;
    script.start(QStringLiteral(RELEASE_KEY_SCRIPT), {folder.filePath("keys")});
    QVERIFY(script.waitForFinished(30'000));
    QCOMPARE(script.exitCode(), 0);
    const QString publicPath = QString::fromUtf8(script.readAllStandardOutput()).trimmed();
    QVERIFY2(publicPath.endsWith("release-signing-key.pub"), qPrintable(publicPath));
    QFile publicKey(publicPath);
    QVERIFY(publicKey.open(QIODevice::ReadOnly));
    const QString privateKey = folder.filePath("keys/release-signing-key.pem");
    QVERIFY(QFile::exists(privateKey));
    // Only the owner may read the private key.
    QCOMPARE(QFile::permissions(privateKey) & (QFile::ReadGroup | QFile::ReadOther | QFile::WriteGroup | QFile::WriteOther), QFile::Permissions());

    QFile sums(folder.filePath("SHA256SUMS"));
    QVERIFY(sums.open(QIODevice::WriteOnly));
    sums.write(kSums);
    sums.close();
    QCOMPARE(QProcess::execute(openssl, {"dgst", "-sha256", "-sign", privateKey, "-out", folder.filePath("SHA256SUMS.sig"), sums.fileName()}), 0);
    QFile signature(folder.filePath("SHA256SUMS.sig"));
    QVERIFY(signature.open(QIODevice::ReadOnly));
    QCOMPARE(checkSignature(kSums, signature.readAll(), publicKey.readAll()), SignatureCheck::Valid);

    // It never overwrites a key and never writes into the repository.
    QProcess again;
    again.start(QStringLiteral(RELEASE_KEY_SCRIPT), {folder.filePath("keys")});
    QVERIFY(again.waitForFinished(30'000));
    QVERIFY(again.exitCode() != 0);
    QProcess inside;
    inside.start(QStringLiteral(RELEASE_KEY_SCRIPT), {QStringLiteral(SOURCE_FOLDER "/build-keys")});
    QVERIFY(inside.waitForFinished(30'000));
    QVERIFY(inside.exitCode() != 0);
    QVERIFY(!QFile::exists(QStringLiteral(SOURCE_FOLDER "/build-keys")));
}

void TestReleaseSignature::keepsKeysOutOfEveryRepository()
{
    if (!kRunsShellScripts)
        QSKIP("Needs a system that runs shell scripts");
    const QString git = QStandardPaths::findExecutable("git");
    if (git.isEmpty() || QStandardPaths::findExecutable("openssl").isEmpty())
        QSKIP("Needs the programs git and openssl");
    const QTemporaryDir folder;
    if (QProcess::execute(git, {"-C", folder.path(), "rev-parse", "--is-inside-work-tree"}) == 0)
        QSKIP("The temporary folder itself lies in a repository");
    // Any other clone, for example a second one of OwlMate or the one of a website
    const QString other = folder.filePath("other");
    QVERIFY(QDir().mkpath(other + "/sub"));
    QCOMPARE(QProcess::execute(git, {"init", "-q", other}), 0);
    for (const QString &target : {other + "/keys", other + "/sub", other + "/sub/new/keys"}) {
        QProcess script;
        script.start(QStringLiteral(RELEASE_KEY_SCRIPT), {target});
        QVERIFY(script.waitForFinished(30'000));
        QVERIFY2(script.exitCode() != 0, qPrintable(target));
        QVERIFY(!QFile::exists(target + "/release-signing-key.pem"));
    }
    QVERIFY(!QFile::exists(other + "/keys"));
    QVERIFY(!QFile::exists(other + "/sub/new"));
}

// scripts/sign-release.sh, with a fake gh that serves a release from a folder
void TestReleaseSignature::signsOnlyWhatWasChecked()
{
    if (!kRunsShellScripts)
        QSKIP("Needs a system that runs shell scripts");
    const QString git = QStandardPaths::findExecutable("git");
    const QString openssl = QStandardPaths::findExecutable("openssl");
    if (git.isEmpty() || openssl.isEmpty() || QStandardPaths::findExecutable("bash").isEmpty())
        QSKIP("Needs the programs git, openssl and bash");
    const QTemporaryDir folder;
    // A repository on GitHub, as a local one, and the clone of the maintainer. Two commits on main, the tag on the
    // second one.
    const auto runGit = [&](const QStringList &arguments) {
        QProcess process;
        process.start(git, QStringList{"-c", "user.name=Test", "-c", "user.email=test@example.invalid", "-c", "init.defaultBranch=main", "-c",
                                       "commit.gpgsign=false", "-c", "tag.gpgsign=false"}
                               + arguments);
        return process.waitForFinished(30'000) && process.exitCode() == 0 ? std::optional(process.readAllStandardOutput().trimmed())
                                                                          : std::nullopt;
    };
    const QString origin = folder.filePath("origin.git");
    const QString maker = folder.filePath("maker");
    const QString clone = folder.filePath("clone");
    QVERIFY(runGit({"init", "-q", "--bare", origin}));
    QVERIFY(runGit({"init", "-q", maker}));
    QVERIFY(runGit({"-C", maker, "commit", "-q", "--allow-empty", "-m", "first"}));
    const QByteArray parent = runGit({"-C", maker, "rev-parse", "HEAD"}).value_or(QByteArray());
    QVERIFY(runGit({"-C", maker, "commit", "-q", "--allow-empty", "-m", "Release 0.2.0"}));
    QVERIFY(runGit({"-C", maker, "tag", "v0.2.0"}));
    QVERIFY(runGit({"-C", maker, "push", "-q", origin, "main", "v0.2.0"}));
    const QByteArray commit = runGit({"-C", maker, "rev-parse", "v0.2.0^{commit}"}).value_or(QByteArray());
    QCOMPARE(commit.size(), 40);
    QVERIFY(runGit({"clone", "-q", origin, clone}));
    QVERIFY(runGit({"-C", clone, "tag", "-d", "v0.2.0"})); // fetched by the script
    // GitHub as the script sees it. The origin of the clone does not count.
    QString gitUrl = origin;
    QVERIFY(runGit({"-C", clone, "remote", "set-url", "origin", folder.filePath("elsewhere.git")}));
    // A folder for the packages that does not exist yet, as on the first run. The script creates it.
    const QString work = folder.filePath("cache/owlmate-sign");
    QProcess keys;
    keys.start(QStringLiteral(RELEASE_KEY_SCRIPT), {folder.filePath("keys")});
    QVERIFY(keys.waitForFinished(30'000));
    QCOMPARE(keys.exitCode(), 0);
    const QString publicPath = folder.filePath("keys/release-signing-key.pub");
    const QString privatePath = folder.filePath("keys/release-signing-key.pem");
    // Another key pair, whose public key does not fit the private one above
    QProcess otherKeys;
    otherKeys.start(QStringLiteral(RELEASE_KEY_SCRIPT), {folder.filePath("other-keys")});
    QVERIFY(otherKeys.waitForFinished(30'000));
    QCOMPARE(otherKeys.exitCode(), 0);
    QVERIFY(QDir().mkpath(folder.filePath("bin")));
    QFile gh(folder.filePath("bin/gh"));
    QVERIFY(gh.open(QIODevice::WriteOnly));
    // GitHub as the script uses it: a release that is a draft or not, its files, the upload, publishing, the
    // attestations and the commit of the tag. Whatever fails here would fail on GitHub as well.
    gh.write("#!/bin/sh\n"
             "case \"$1 $2\" in\n"
             "'release view') [ -n \"$FAKE_DRAFT\" ] || exit 1; echo \"$FAKE_DRAFT\" ;;\n"
             "'release download') while [ $# -gt 0 ]; do [ \"$1\" = --dir ] && dir=$2; shift; done\n"
             "  cp -R \"$FAKE_RELEASE\"/. \"$dir\"/ ;;\n"
             "'release upload') [ -z \"$FAKE_UPLOAD_FAILS\" ] || exit 1; cp \"$4\" \"$FAKE_UPLOADED\" ;;\n"
             "'release edit') [ -z \"$FAKE_EDIT_FAILS\" ] || exit 1; [ -f \"$FAKE_UPLOADED\" ] || exit 1\n"
             "  echo \"$*\" > \"$FAKE_PUBLISHED\" ;;\n"
             "'attestation verify') echo \"$*\" >> \"$FAKE_ATTESTED\"\n"
             "  case \"$3\" in */\"$FAKE_UNATTESTED\") exit 1 ;; esac ;;\n"
             "api*) echo \"$FAKE_COMMIT\" ;;\n"
             "*) exit 1 ;;\n"
             "esac\n");
    gh.close();
    QVERIFY(gh.setPermissions(gh.permissions() | QFile::ExeOwner));

    const QString release = folder.filePath("release");
    const QString uploaded = folder.filePath("uploaded.sig");
    const QString published = folder.filePath("published");
    const QString attested = folder.filePath("attested");
    const auto writeFile = [](const QString &path, const QByteArray &content) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(content) == content.size();
    };
    // A release as release.yml publishes it
    const auto publish = [&](const QByteArray &package) {
        QDir(release).removeRecursively();
        QDir().mkpath(release);
        const QByteArray sums = QCryptographicHash::hash("new version\n", QCryptographicHash::Sha256).toHex()
            + "  OwlMate-0.2.0-linux-x86_64.AppImage\n";
        return writeFile(release + "/SHA256SUMS", sums) && writeFile(release + "/OwlMate-0.2.0-linux-x86_64.AppImage", package);
    };
    struct Run {
        int exitCode;
        QByteArray output;
    };
    // What GitHub does, changed by the cases below
    QString draft = "true";
    QString unattested;
    bool uploadFails = false;
    bool editFails = false;
    QString signingPublicKey = publicPath;
    const auto sign = [&](const QByteArray &answer, const QByteArray &tagCommit, const QStringList &options = {},
                          const QString &tag = QStringLiteral("v0.2.0")) {
        QFile::remove(uploaded);
        QFile::remove(published);
        QFile::remove(attested);
        QProcess script;
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert("PATH", folder.filePath("bin") + u':' + environment.value("PATH"));
        environment.insert("FAKE_RELEASE", release);
        environment.insert("FAKE_UPLOADED", uploaded);
        environment.insert("FAKE_PUBLISHED", published);
        environment.insert("FAKE_ATTESTED", attested);
        environment.insert("FAKE_COMMIT", QString::fromLatin1(tagCommit));
        environment.insert("FAKE_DRAFT", draft);
        environment.insert("FAKE_UNATTESTED", unattested);
        environment.insert("FAKE_UPLOAD_FAILS", uploadFails ? "1" : "");
        environment.insert("FAKE_EDIT_FAILS", editFails ? "1" : "");
        environment.insert("OWLMATE_REPOSITORY", "example/owlmate");
        environment.insert("OWLMATE_PUBLIC_KEY", signingPublicKey);
        environment.insert("OWLMATE_CLONE", clone);
        environment.insert("OWLMATE_GIT_URL", gitUrl);
        environment.insert("OWLMATE_WORK_DIR", work);
        script.setProcessEnvironment(environment);
        script.setProcessChannelMode(QProcess::MergedChannels);
        script.start(QStringLiteral(SOURCE_FOLDER "/scripts/sign-release.sh"), options + QStringList{tag, privatePath});
        script.write(answer);
        script.closeWriteChannel();
        if (!script.waitForFinished(60'000))
            return Run{-1, QByteArray("no end")};
        return Run{script.exitCode(), script.readAll()};
    };

    const auto readFile = [](const QString &path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto nothingDone = [&] { return !QFile::exists(uploaded) && !QFile::exists(published); };

    // A draft: shows what it signs, asks, signs, uploads and only then publishes
    QVERIFY(publish("new version\n"));
    Run run = sign("y\n", commit);
    QVERIFY2(run.exitCode == 0, run.output.constData());
    QVERIFY(run.output.contains(commit));
    QVERIFY(run.output.contains("OwlMate-0.2.0-linux-x86_64.AppImage"));
    QVERIFY(run.output.contains("draft"));
    QFile publicKey(publicPath);
    QVERIFY(publicKey.open(QIODevice::ReadOnly));
    const QByteArray publicPem = publicKey.readAll();
    QCOMPARE(checkSignature(readFile(release + "/SHA256SUMS"), readFile(uploaded), publicPem), SignatureCheck::Valid);
    QCOMPARE(readFile(published).trimmed(), QByteArray("release edit v0.2.0 --repo example/owlmate --draft=false --latest"));
    // Every file was checked, SHA256SUMS included, for this workflow, main and the commit of the tag.
    const QList<QByteArray> checks = readFile(attested).trimmed().split('\n');
    QCOMPARE(checks.size(), 2);
    for (const QByteArray &name : {QByteArray("/OwlMate-0.2.0-linux-x86_64.AppImage "), QByteArray("/SHA256SUMS ")}) {
        const auto found = std::find_if(checks.begin(), checks.end(), [&](const QByteArray &line) { return line.contains(name); });
        QVERIFY2(found != checks.end(), name.constData());
        QVERIFY2(found->endsWith(" --repo example/owlmate --signer-workflow example/owlmate/.github/workflows/release.yml"
                                 " --source-ref refs/heads/main --source-digest "
                                 + commit + " --deny-self-hosted-runners"),
                 found->constData());
    }
    // Without a yes nothing
    for (const QByteArray &answer : {QByteArray(), QByteArray("\n"), QByteArray("n\n")}) {
        run = sign(answer, commit);
        QVERIFY2(run.exitCode != 0, run.output.constData());
        QVERIFY(nothingDone());
    }
    // A file without a valid attestation, SHA256SUMS as well
    for (const QString &name : {QStringLiteral("OwlMate-0.2.0-linux-x86_64.AppImage"), QStringLiteral("SHA256SUMS")}) {
        unattested = name;
        run = sign("y\n", commit);
        QVERIFY2(run.exitCode != 0, run.output.constData());
        QVERIFY2(run.output.contains("No valid attestation"), run.output.constData());
        QVERIFY(!run.output.contains("Release:  "));
        // A draft always comes from release.yml with its attestations, so there is no way around it.
        QVERIFY2(!run.output.contains("Only for published releases"), run.output.constData());
        QVERIFY(nothingDone());
    }
    run = sign("y\n", commit, {"--no-attestations"});
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY2(run.output.contains("drafts are always checked"), run.output.constData());
    QVERIFY(!run.output.contains("Release:  "));
    QVERIFY(nothingDone());
    // Published releases from before the attestations: refused without the option, which it names
    draft = "false";
    run = sign("y\n", commit);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY2(run.output.contains("Only for published releases from before the attestations"), run.output.constData());
    QVERIFY(nothingDone());
    // With it, they are signed with a warning and stay as they are.
    run = sign("y\n", commit, {"--no-attestations"});
    QVERIFY2(run.exitCode == 0, run.output.constData());
    QVERIFY2(run.output.contains("WARNING: --no-attestations"), run.output.constData());
    QVERIFY(!QFile::exists(attested));
    QVERIFY(QFile::exists(uploaded));
    QVERIFY(!QFile::exists(published));
    // A failed upload may have removed the old signature already.
    uploadFails = true;
    run = sign("y\n", commit, {"--no-attestations"});
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY2(run.output.contains("may now have no SHA256SUMS.sig"), run.output.constData());
    QVERIFY(nothingDone());
    uploadFails = false;
    draft = "true";
    unattested.clear();
    // A signature that does not fit the key of the app
    signingPublicKey = folder.filePath("other-keys/release-signing-key.pub");
    run = sign("y\n", commit);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY2(run.output.contains("does not fit"), run.output.constData());
    QVERIFY(nothingDone());
    signingPublicKey = publicPath;
    // The upload fails: still a draft
    uploadFails = true;
    run = sign("y\n", commit);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY2(run.output.contains("stays a draft"), run.output.constData());
    QVERIFY(nothingDone());
    uploadFails = false;
    // Publishing fails after the upload: says what to run
    editFails = true;
    run = sign("y\n", commit);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY(QFile::exists(uploaded));
    QVERIFY(!QFile::exists(published));
    QVERIFY2(run.output.contains("gh release edit v0.2.0 --repo example/owlmate --draft=false --latest"), run.output.constData());
    editFails = false;
    // A release that is published already gets the signature and stays as it is.
    draft = "false";
    run = sign("y\n", commit);
    QVERIFY2(run.exitCode == 0, run.output.constData());
    QVERIFY2(run.output.contains("already published"), run.output.constData());
    QCOMPARE(checkSignature(readFile(release + "/SHA256SUMS"), readFile(uploaded), publicPem), SignatureCheck::Valid);
    QVERIFY(!QFile::exists(published));
    // No release at all
    draft.clear();
    run = sign("y\n", commit);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY(nothingDone());
    draft = "true";
    // A draft whose tag does not exist on GitHub
    run = sign("y\n", commit, {}, "v0.3.0");
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY2(run.output.contains("has no tag v0.3.0"), run.output.constData());
    QVERIFY(nothingDone());
    // A file that does not fit its checksum
    QVERIFY(publish("other version\n"));
    run = sign("y\n", commit);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY(nothingDone());
    // A file that SHA256SUMS does not cover
    QVERIFY(publish("new version\n"));
    QVERIFY(writeFile(release + "/OwlMate-0.2.0-extra.zip", "extra"));
    run = sign("y\n", commit);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY(nothingDone());
    // Names are compared as they are: the dot of this one would match the dash of the listed one in a pattern.
    QVERIFY(publish("new version\n"));
    QVERIFY(writeFile(release + "/OwlMate.0.2.0-linux-x86_64.AppImage", "extra"));
    run = sign("y\n", commit);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY(nothingDone());
    // Hidden files count as well.
    QVERIFY(publish("new version\n"));
    QVERIFY(writeFile(release + "/.hidden", "extra"));
    run = sign("y\n", commit);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY(nothingDone());
    // GitHub names another commit than git, even one on main
    QVERIFY(publish("new version\n"));
    run = sign("y\n", parent);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY(nothingDone());
    // A commit that nobody knows
    run = sign("y\n", QByteArray(40, '0'));
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY(nothingDone());
    // The tag was moved on GitHub after this clone had fetched it.
    QVERIFY(runGit({"-C", maker, "tag", "-f", "v0.2.0", QString::fromLatin1(parent)}));
    QVERIFY(runGit({"-C", maker, "push", "-q", "-f", origin, "v0.2.0"}));
    run = sign("y\n", parent);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY(nothingDone());
    // GitHub cannot be reached.
    gitUrl = folder.filePath("missing.git");
    run = sign("y\n", parent);
    QVERIFY2(run.exitCode != 0, run.output.constData());
    QVERIFY2(run.output.contains("could not be reached"), run.output.constData());
    QVERIFY(nothingDone());
    // The work folder, on a disk of choice, is empty again.
    QCOMPARE(QDir(work).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot), QStringList());
}

QTEST_GUILESS_MAIN(TestReleaseSignature)
#include "tst_release_signature.moc"
