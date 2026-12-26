// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "update/daily_check.h"

#include <QSettings>
#include <QSignalSpy>
#include <QTest>

// Whether the app may look for new versions by itself, and when, with a clock of the test
class TestDailyCheck : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void asksFirst();
    void remembersTheAnswer();
    void isDueOnceADay();
    void distrustsAWrongClock();
    void groupsAreSeparate();
};

namespace {

const QDateTime kStart(QDate(2027, 3, 1), QTime(9, 0), QTimeZone::UTC);

} // namespace

void TestDailyCheck::init()
{
    QSettings().clear();
}

void TestDailyCheck::asksFirst()
{
    DailyCheck check(QStringLiteral("appUpdate"));
    check.setClock([] { return kStart; });
    QVERIFY(check.isAsking());
    QVERIFY(!check.isEnabled());
    // Without an answer never
    QVERIFY(!check.isDue());
    check.remember();
    QVERIFY(!check.isDue());
}

void TestDailyCheck::remembersTheAnswer()
{
    {
        DailyCheck check(QStringLiteral("appUpdate"));
        QSignalSpy changed(&check, &DailyCheck::changed);
        QVERIFY(check.setEnabled(false));
        QVERIFY(!check.isAsking());
        QVERIFY(!check.isEnabled());
        QCOMPARE(changed.size(), 1);
        QVERIFY(!check.setEnabled(false));
    }
    {
        DailyCheck check(QStringLiteral("appUpdate"));
        QVERIFY(!check.isAsking());
        QVERIFY(!check.isEnabled());
        QVERIFY(check.setEnabled(true));
    }
    DailyCheck check(QStringLiteral("appUpdate"));
    QVERIFY(check.isEnabled());
}

void TestDailyCheck::isDueOnceADay()
{
    QDateTime now = kStart;
    DailyCheck check(QStringLiteral("appUpdate"));
    check.setClock([&now] { return now; });
    check.setEnabled(true);
    QVERIFY(check.isDue());
    check.remember();
    QCOMPARE(check.last(), kStart);
    QVERIFY(!check.isDue());
    now = kStart.addSecs(23 * 3600);
    QVERIFY(!check.isDue());
    now = kStart.addSecs(24 * 3600 + 1);
    QVERIFY(check.isDue());
    // Also after a restart of the app
    DailyCheck again(QStringLiteral("appUpdate"));
    again.setClock([&now] { return now; });
    QCOMPARE(again.last(), kStart);
    QVERIFY(again.isDue());
    check.setEnabled(false);
    QVERIFY(!check.isDue());
}

void TestDailyCheck::distrustsAWrongClock()
{
    QDateTime now = kStart;
    DailyCheck check(QStringLiteral("appUpdate"));
    check.setClock([&now] { return now; });
    check.setEnabled(true);
    check.remember();
    // The clock went back a week, so the last search lies in the future.
    now = kStart.addDays(-7);
    QVERIFY(check.isDue());
}

void TestDailyCheck::groupsAreSeparate()
{
    DailyCheck app(QStringLiteral("appUpdate"));
    DailyCheck stockfish(QStringLiteral("stockfish"));
    app.setEnabled(true);
    QVERIFY(stockfish.isAsking());
    QCOMPARE(QSettings().value("appUpdate/checksDaily"), true);
    QVERIFY(!QSettings().contains("stockfish/checksDaily"));
}

int main(int argc, char **argv)
{
    return runAppTest<TestDailyCheck>(argc, argv);
}
#include "tst_daily_check.moc"
