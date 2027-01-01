// SPDX-License-Identifier: GPL-3.0-or-later
#include "releases/checksum_list.h"

#include <QTest>

// The file SHA256SUMS of a release, as release.yml writes it with sha256sum
class TestChecksumList : public QObject
{
    Q_OBJECT

private slots:
    void readsWhatSha256sumWrites();
    void refusesEverythingElse_data();
    void refusesEverythingElse();
};

namespace {

const QByteArray kA(64, 'a');
const QByteArray kB = QByteArray(63, '0') + 'F';

} // namespace

void TestChecksumList::readsWhatSha256sumWrites()
{
    const auto sums = readChecksums(kA + "  OwlMate-0.2.0-linux-x86_64.AppImage\n" + kB + " *OwlMate 0.2.0.exe\r\n\n");
    QVERIFY(sums);
    QCOMPARE(sums->size(), 2);
    QCOMPARE(sums->value("OwlMate-0.2.0-linux-x86_64.AppImage"), QByteArray(32, '\xaa'));
    QCOMPARE(sums->value("OwlMate 0.2.0.exe"), QByteArray(31, '\0') + '\x0f');
    QCOMPARE(readChecksums("")->size(), 0);
}

void TestChecksumList::refusesEverythingElse_data()
{
    QTest::addColumn<QByteArray>("text");
    QTest::newRow("short sum") << kA.chopped(1) + "  file\n";
    QTest::newRow("long sum") << kA + "a  file\n";
    QTest::newRow("not hexadecimal") << "g" + kA.sliced(1) + "  file\n";
    QTest::newRow("one space") << kA + " file\n";
    QTest::newRow("no name") << kA + "  \n";
    QTest::newRow("twice") << kA + "  file\n" + kB + "  file\n";
    QTest::newRow("folder") << kA + "  dist/file\n";
    QTest::newRow("escaped name") << "\\" + kA + "  fi\\nle\n";
    QTest::newRow("other format") << "SHA256 (file) = " + kA + '\n';
    QTest::newRow("html") << QByteArray("<html><body>Not Found</body></html>");
}

void TestChecksumList::refusesEverythingElse()
{
    QFETCH(QByteArray, text);
    QVERIFY(!readChecksums(text));
}

QTEST_GUILESS_MAIN(TestChecksumList)
#include "tst_checksum_list.moc"
