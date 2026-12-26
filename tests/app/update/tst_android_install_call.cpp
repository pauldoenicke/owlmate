// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/android_install_call.h"

#include <QFile>
#include <QRegularExpression>
#include <QTest>

// C++ calls AppInstall.install() through JNI, where a wrong signature or a wrong answer only shows on a phone. This
// compares both sides on every system.
class TestAndroidInstallCall : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void signatureFitsTheJava();
    void answersFitTheJava();

private:
    QString java_;
};

void TestAndroidInstallCall::initTestCase()
{
    QFile source(QStringLiteral(ANDROID_FOLDER "/src/") + QString::fromLatin1(kAppInstallClass) + QStringLiteral(".java"));
    QVERIFY2(source.open(QIODevice::ReadOnly), qPrintable(source.fileName()));
    java_ = QString::fromUtf8(source.readAll());
}

void TestAndroidInstallCall::signatureFitsTheJava()
{
    const QString package = QString::fromLatin1(kAppInstallClass).section(u'/', 0, -2).replace(u'/', u'.');
    QVERIFY(java_.contains(QStringLiteral("package %1;").arg(package)));
    QVERIFY(java_.contains(QStringLiteral("public final class AppInstall")));
    QCOMPARE(QString::fromLatin1(kAppInstallMethod), u"install");
    // The parameters as Java names them and as JNI writes them
    QVERIFY(java_.contains(QStringLiteral("import android.app.Activity;")));
    QVERIFY(java_.contains(QRegularExpression(QStringLiteral(R"(public static int install\(Activity \w+, String \w+\))"))));
    QCOMPARE(QByteArray(kAppInstallSignature), "(Landroid/app/Activity;Ljava/lang/String;)I");
    // Only one method of that name, so that nothing else is meant
    QCOMPARE(java_.count(QRegularExpression(QStringLiteral(R"(\bint install\()"))), 1);
}

void TestAndroidInstallCall::answersFitTheJava()
{
    const auto value = [this](const QString &name) {
        const QRegularExpressionMatch match =
            QRegularExpression(QStringLiteral(R"(public static final int %1 = (\d+);)").arg(name)).match(java_);
        return match.hasMatch() ? match.captured(1).toInt() : -1;
    };
    QCOMPARE(value(QStringLiteral("FAILED")), static_cast<int>(AndroidInstallAnswer::Failed));
    QCOMPARE(value(QStringLiteral("HANDED_OVER")), static_cast<int>(AndroidInstallAnswer::HandedOver));
    QCOMPARE(value(QStringLiteral("NEEDS_PERMISSION")), static_cast<int>(AndroidInstallAnswer::NeedsPermission));
    // A call that does not reach Java returns zero, which must never mean success.
    QCOMPARE(static_cast<int>(AndroidInstallAnswer::Failed), 0);
}

QTEST_GUILESS_MAIN(TestAndroidInstallCall)
#include "tst_android_install_call.moc"
