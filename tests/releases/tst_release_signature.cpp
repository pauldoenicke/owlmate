// SPDX-License-Identifier: GPL-3.0-or-later
#include "releases/release_signature.h"
#include "signing_keys.h"

#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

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
};

namespace {

const QByteArray kSums = "4a5b  OwlMate-0.2.0-linux-x86_64.AppImage\n";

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

QTEST_GUILESS_MAIN(TestReleaseSignature)
#include "tst_release_signature.moc"
