// SPDX-License-Identifier: GPL-3.0-or-later
// The coach on an upright phone, with the areas that the system covers: his text is readable, and everything else can
// still be reached with a finger.
#include "engine_script.h"

#include "analysis/analysis_settings.h"
#include "analysis/game_analysis.h"
#include "app_window.h"
#include "coach/best_move.h"
#include "coach/coach.h"

#include <QAccessible>
#include <QMarginsF>
#include <QPointingDevice>
#include <QQmlContext>
#include <QQmlProperty>
#include <QScopeGuard>

#include <functional>

namespace {

constexpr int kWeakMove = 18; // 9... b5 in the Opera Game
constexpr int kGoodMove = 19; // 10. Nxb5
// Height of a line in the fonts of iOS and Android
constexpr double lineOfPhones(double pixelSize) { return 1.2 * pixelSize; }

} // namespace

class TestCoachPhone : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup() { QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join('\n'))); }

    void textIsReadable_data() { addPhones(); }
    void textIsReadable();
    void everythingInReach_data() { addPhones(); }
    void everythingInReach();
    void controlsStayInPlace();
    void nextStepsByTouch();
    void saysWhyThereIsNoKeyMove();
    void longTextCanBeEnlarged();
    void everyTabCanBeEnlarged();
    void largeTextShowsTheCoach();
    void playersFitIntoOneLine();

private:
    static void addPhones()
    {
        QTest::addColumn<QSize>("size");
        QTest::addColumn<int>("top");
        QTest::addColumn<int>("bottom");
        QTest::addColumn<int>("lines");
        QTest::newRow("440x956") << QSize(440, 956) << 62 << 34 << 5;
        QTest::newRow("430x932") << QSize(430, 932) << 59 << 34 << 5;
        QTest::newRow("393x852") << QSize(393, 852) << 59 << 34 << 5;
        QTest::newRow("412x915") << QSize(412, 915) << 52 << 24 << 5;
        QTest::newRow("375x812") << QSize(375, 812) << 50 << 34 << 4;
        QTest::newRow("360x800") << QSize(360, 800) << 24 << 24 << 4;
    }
    void resize(const QSize &size, int top, int bottom)
    {
        app_->resize(size);
        QQmlProperty(app_->window(), "SafeArea.additionalMargins", qmlContext(app_->window())).write(QVariant::fromValue(QMarginsF(0, top, 0, bottom)));
        draw();
    }
    void draw() { app_->window()->grabWindow(); }
    void setTab(const char *tab) { app_->item("AnalysisPage")->setProperty("chosenTab", tab); draw(); }
    void goToPly(int ply)
    {
        app_->session()->goTo(static_cast<int>(opera_.game.mainLine()[static_cast<std::size_t>(ply)]));
        QCoreApplication::processEvents();
        draw();
    }
    void tap(const QPoint &point)
    {
        draw();
        QTest::touchEvent(app_->window(), finger_.get()).press(0, point);
        QTest::touchEvent(app_->window(), finger_.get()).release(0, point);
        QCoreApplication::processEvents();
        draw();
    }
    void tap(QQuickItem *item) { tap(AppWindow::center(item)); }
    QString layer() { return app_->window()->property("topLayer").toString(); }
    QString tooltip()
    {
        for (const QObject *object : app_->window()->findChildren<QObject *>()) {
            if (QString::fromLatin1(object->metaObject()->className()).contains("ToolTip") && object->property("visible").toBool())
                return object->property("text").toString();
        }
        return {};
    }
    // Also disabled ones
    static QList<QQuickItem *> allIn(QQuickItem *root, const QString &type)
    {
        QList<QQuickItem *> found;
        if (!root || !root->isVisible())
            return found;
        if (QString::fromLatin1(root->metaObject()->className()).startsWith(type + "_QML"))
            found << root;
        for (QQuickItem *child : root->childItems())
            found += allIn(child, type);
        return found;
    }
    QQuickItem *control(const QString &name)
    {
        QList<QQuickItem *> open{app_->window()->contentItem()};
        while (!open.isEmpty()) {
            QQuickItem *item = open.takeLast();
            if (!item->isVisible())
                continue;
            if (item->inherits("QQuickAbstractButton") && item->property("text").toString() == name)
                return item;
            open += item->childItems();
        }
        return nullptr;
    }
    // Where every line of the text of the coach is on the screen
    QList<QRectF> lines()
    {
        QMap<int, QRectF> found;
        for (QQuickItem *text : allIn(app_->item("CoachBubble"), "AppText")) {
            const QRectF area = AppWindow::area(text);
            found[qRound(area.top())] |= area;
        }
        return found.values();
    }
    bool isFading()
    {
        QQuickItem *bubble = app_->item("CoachBubble");
        for (QQuickItem *child : bubble->childItems()) {
            if (child->isVisible() && child->height() > 0 && child->property("atTop").isValid() && !child->property("atTop").toBool())
                return qAbs(AppWindow::area(child).bottom() - AppWindow::area(bubble).bottom()) < 1;
        }
        return false;
    }

    AnalyzedGame opera_ = readAnalyzedGame("opera");
    EngineScript script_;
    QStringList arguments_;
    std::unique_ptr<QPointingDevice> finger_{QTest::createTouchDevice()};
    std::unique_ptr<AppWindow> app_;
};

void TestCoachPhone::initTestCase()
{
    script_.add(opera_);
    arguments_ = script_.arguments();
    app_ = std::make_unique<AppWindow>(AppWindow::withoutInternet(), engineProgram(TEST_ENGINE, [this] { return arguments_; }));
    app_->window()->setProperty("phone", true);
    app_->window()->setProperty("swipesBack", true);
    QVERIFY(app_->open({440, 956}));
}

void TestCoachPhone::init()
{
    app_->appearance()->setTextSize(100);
    app_->singleton<BestMove>("BestMove")->setShown(true);
    app_->singleton<AnalysisSettings>("AnalysisSettings")->reset();
    app_->session()->markSaved();
    app_->session()->setGame(opera_.game);
    auto *analysis = app_->singleton<GameAnalysis>("GameAnalysis");
    analysis->start();
    QVERIFY(AppWindow::waitUntil([&] { return analysis->state() == GameAnalysis::Finished; }));
    app_->window()->setProperty("view", "analysis");
    app_->window()->setProperty("wantsOverview", false);
    app_->item("AnalysisPage")->property("commands").value<QObject *>()->property("draw").value<QObject *>()->setProperty("checked", false);
    resize({440, 956}, 62, 34);
    setTab("coach");
    goToPly(kWeakMove);
}

void TestCoachPhone::textIsReadable()
{
    QFETCH(QSize, size);
    QFETCH(int, top);
    QFETCH(int, bottom);
    QFETCH(int, lines);
    resize(size, top, bottom);
    // The board does not pay for it.
    QVERIFY(app_->item("Board"));
    QCOMPARE(app_->item("Board")->width(), (size.width() - 16) / 8 * 8);
    QQuickItem *bubble = app_->item("CoachBubble");
    QVERIFY2(bubble, "There is no coach below the board.");
    const double pixelSize = allIn(bubble, "CoachText").value(0)->property("pixelSize").toDouble();
    QVERIFY(pixelSize >= 15);
    qInfo() << "Height of the text:" << bubble->height() << "with" << pixelSize << "px";
    QVERIFY2(bubble->height() >= lines * lineOfPhones(pixelSize), qPrintable(QStringLiteral("%1 px for the text").arg(bubble->height())));
    int longest = 0;
    int complete = 0;
    int texts = 0;
    for (int ply = 1; ply < static_cast<int>(opera_.evaluations.size()); ++ply) {
        goToPly(ply);
        const QRectF view = AppWindow::area(bubble).adjusted(0, -1, 0, 1);
        const QList<QRectF> all = this->lines();
        QVERIFY(!all.isEmpty());
        qsizetype whole = 0;
        for (const QRectF &line : all)
            whole += view.contains(QRectF(view.left(), line.top(), 1, line.height()));
        const QByteArray where = "after " + QByteArray::number(ply) + " half-moves, " + QByteArray::number(whole) + " of " + QByteArray::number(all.size()) + " lines";
        // Fonts of the desktop may have higher lines.
        if (all.constFirst().height() <= qCeil(lineOfPhones(pixelSize)))
            QVERIFY2(whole >= qMin<qsizetype>(lines, all.size()), where);
        QVERIFY2(whole == all.size() || isFading(), where);
        longest = qMax<int>(longest, int(all.size()));
        complete += whole == all.size();
        ++texts;
    }
    qInfo() << "Longest text:" << longest << "lines, completely in view:" << complete << "of" << texts;
}

void TestCoachPhone::everythingInReach()
{
    QFETCH(QSize, size);
    QFETCH(int, top);
    QFETCH(int, bottom);
    resize(size, top, bottom);
    QAccessible::setActive(true);
    const auto restore = qScopeGuard([] { QAccessible::setActive(false); });
    const QRectF space(0, top, size.width(), size.height() - top - bottom);
    QList<QRectF> taken;
    for (const char *name : {"Zum Anfang", "Zug zurück", "Zug vor", "Zum Ende", "Nächster Schlüsselzug", "Brett drehen", "Zeichenmodus",
                             "Besten Zug ausblenden", "Analyse einstellen …", "Statt des Bretts zeigen"}) {
        QQuickItem *button = control(name);
        QVERIFY2(button, name);
        const QRectF area = AppWindow::area(button);
        QVERIFY2(area.width() >= 44 && area.height() >= 44, name);
        QVERIFY2(space.contains(area), name);
        QCOMPARE(QAccessible::queryAccessibleInterface(button)->text(QAccessible::Name), name);
        for (const QRectF &other : taken)
            QVERIFY2(!other.intersects(area), name);
        taken << area;
    }
    for (QQuickItem *tab : app_->item("PanelTabs")->childItems()) {
        if (tab->isVisible() && !tab->property("text").toString().isEmpty())
            QVERIFY(tab->width() >= 44 && tab->height() >= 44);
    }
    // They do what they say.
    tap(control("Zug vor"));
    QCOMPARE(app_->session()->currentNode(), static_cast<int>(opera_.game.mainLine()[kGoodMove]));
    tap(control("Zug zurück"));
    tap(control("Nächster Schlüsselzug"));
    QCOMPARE(app_->session()->currentNode(), static_cast<int>(opera_.game.mainLine()[kGoodMove]));
    const bool flipped = app_->item("Board")->property("flipped").toBool();
    tap(control("Brett drehen"));
    QCOMPARE(app_->item("Board")->property("flipped").toBool(), !flipped);
    tap(control("Brett drehen"));
    tap(control("Zeichenmodus"));
    QCOMPARE(layer(), "drawing");
    QVERIFY(control("Alle Markierungen löschen"));
    const double left = app_->item("CoachBubble")->height();
    QVERIFY2(left >= 2 * 17, QByteArray::number(left));
    tap(control("Zeichenmodus"));
    QCOMPARE(layer(), "");
}

// The thumb rests on them.
void TestCoachPhone::controlsStayInPlace()
{
    for (const QSize size : {QSize(440, 956), QSize(360, 800)}) {
        resize(size, 24, 24);
        setTab("coach");
        const auto places = [this] {
            QList<QRectF> found;
            for (const char *name : {"Zum Anfang", "Zug zurück", "Zug vor", "Zum Ende", "Nächster Schlüsselzug", "Brett drehen", "Zeichenmodus"})
                found << (control(name) ? AppWindow::area(control(name)) : QRectF());
            return found;
        };
        const QList<QRectF> expected = places();
        QVERIFY(!expected.contains(QRectF()));
        for (const char *tab : {"moves", "lines", "overview", "coach"}) {
            setTab(tab);
            for (const int ply : {0, 5, kWeakMove, kGoodMove}) {
                goToPly(ply);
                QCOMPARE(places(), expected);
            }
        }
    }
}

void TestCoachPhone::nextStepsByTouch()
{
    const int weak = app_->session()->currentNode();
    QQuickItem *note = app_->item("BestMoveNote");
    QVERIFY(note);
    QQuickItem *link = allIn(note, "MoveLink").value(0);
    QVERIFY(link);
    // At least 44 pixels for the finger, although the line is much lower
    const QPoint center = AppWindow::center(link);
    const double top = AppWindow::area(control("Besten Zug ausblenden")).top();
    for (const QPoint point : {center, QPoint(center.x(), int(top) + 2), QPoint(center.x(), int(top) + 42), center - QPoint(30, 0), center + QPoint(30, 0)}) {
        goToPly(kWeakMove);
        tap(point);
        QCOMPARE(app_->session()->lastMove(), "9… Kd8");
    }
    // The way back is there without any search.
    QQuickItem *back = control("Zurück zur Partie");
    QVERIFY(back);
    QVERIFY(back->height() >= 44);
    const QList<QRectF> explanation = lines();
    QVERIFY(!explanation.isEmpty());
    QVERIFY(explanation.constLast().bottom() <= AppWindow::area(back).top());
    tap(back);
    QCOMPARE(app_->session()->currentNode(), weak);
    QVERIFY(!control("Zurück zur Partie"));
}

void TestCoachPhone::saysWhyThereIsNoKeyMove()
{
    // White made no weak move.
    app_->singleton<AnalysisSettings>("AnalysisSettings")->setOnlyOwnMistakes(true);
    draw();
    const int before = app_->session()->currentNode();
    QQuickItem *button = control("Nächster Schlüsselzug");
    QVERIFY(button);
    QVERIFY(!button->isEnabled());
    QVERIFY(tooltip().isEmpty());
    tap(button);
    QTRY_COMPARE(tooltip(), "Weiß hat keinen schwachen Zug gemacht.");
    QCOMPARE(app_->session()->currentNode(), before);
}

void TestCoachPhone::longTextCanBeEnlarged()
{
    // Large enough that the text does not fit, but still with the coach below the board
    app_->appearance()->setTextSize(150);
    resize({440, 956}, 62, 34);
    int ply = 0;
    const auto isCut = [this] {
        QQuickItem *bubble = app_->item("CoachBubble");
        return bubble && bubble->property("contentHeight").toDouble() > bubble->height() + 1;
    };
    while (++ply < static_cast<int>(opera_.evaluations.size())) {
        goToPly(ply);
        if (isCut())
            break;
    }
    QVERIFY(isCut());
    QVERIFY(isFading());
    QQuickItem *bubble = app_->item("CoachBubble");
    // At the left edge of the first line, where no move is
    const QPoint text = AppWindow::area(bubble).topLeft().toPoint() + QPoint(4, 8);

    const auto swipe = [this] {
        QTest::touchEvent(app_->window(), finger_.get()).press(0, {4, 700});
        for (int x = 20; x <= 200; x += 20)
            QTest::touchEvent(app_->window(), finger_.get()).move(0, {x, 702});
        QTest::touchEvent(app_->window(), finger_.get()).release(0, {200, 702});
    };
    const QList<std::function<void()>> waysBack{
        [this] { QTest::keyClick(app_->window(), Qt::Key_Escape); },
        [this] { QTest::keyClick(app_->window(), Qt::Key_Back); },
        swipe,
        [this] { tap(control("Zurück zum Brett")); },
    };
    for (const auto &goBack : waysBack) {
        QCOMPARE(layer(), "");
        tap(text);
        QCOMPARE(layer(), "overview");
        QVERIFY(!app_->item("Board"));
        QVERIFY(!isCut());
        QQuickItem *button = control("Zurück zum Brett");
        QVERIFY(button);
        QVERIFY(button->width() >= 44 && button->height() >= 44);
        goBack();
        draw();
        QVERIFY(app_->item("Board"));
        QVERIFY(app_->item("CoachBubble"));
    }
    // It closes before the drawing mode below it.
    app_->window()->setProperty("wantsOverview", true);
    tap(control("Zurück zum Brett"));
    tap(control("Zeichenmodus"));
    app_->window()->setProperty("wantsOverview", true);
    for (const char *expected : {"overview", "drawing", ""}) {
        QCOMPARE(layer(), expected);
        QTest::keyClick(app_->window(), Qt::Key_Back);
        draw();
    }
}

void TestCoachPhone::everyTabCanBeEnlarged()
{
    for (const char *tab : {"coach", "moves", "lines", "overview"}) {
        goToPly(kWeakMove);
        setTab(tab);
        QQuickItem *button = control("Statt des Bretts zeigen");
        QVERIFY2(button, tab);
        tap(button);
        QVERIFY2(!app_->item("Board"), tab);
        QCOMPARE(app_->item("AnalysisPage")->property("tab").toString(), tab);
        if (qstrcmp(tab, "moves") == 0) {
            QVERIFY(app_->item("MoveList")->height() > 500);
            // The chosen move is shown on the board.
            tap(app_->itemWithText("Db3"));
            QVERIFY(app_->item("Board"));
            QCOMPARE(app_->session()->lastMove(), "7. Db3");
        } else {
            QTest::keyClick(app_->window(), Qt::Key_Back);
            draw();
        }
        QVERIFY2(app_->item("Board"), tab);
    }
    // A move in the text is played, it does not enlarge the text.
    setTab("coach");
    goToPly(kWeakMove);
    tap(allIn(app_->item("CoachBubble"), "MoveLink").constFirst());
    QCOMPARE(layer(), "");
    QVERIFY(app_->session()->currentNode() != static_cast<int>(opera_.game.mainLine()[kWeakMove]));
}

void TestCoachPhone::largeTextShowsTheCoach()
{
    app_->appearance()->setTextSize(200);
    for (const QSize size : {QSize(440, 956), QSize(360, 800)}) {
        resize(size, 62, 34);
        app_->item("AnalysisPage")->setProperty("chosenTab", "moves"); // as after the start
        goToPly(kWeakMove);
        // His tab, or a button if there is no space for tabs
        QQuickItem *button = control("Coach") ? control("Coach") : control("Coach und Analyse");
        QVERIFY(button);
        QVERIFY(button->width() >= 44 && button->height() >= 44);
        tap(button);
        QVERIFY(app_->item("CoachBubble"));
        if (QQuickItem *enlarge = control("Statt des Bretts zeigen"))
            tap(enlarge);
        QQuickItem *bubble = app_->item("CoachBubble");
        QVERIFY(bubble);
        QVERIFY2(bubble->height() >= 5 * lineOfPhones(2 * 15), QByteArray::number(bubble->height()));
        QTest::keyClick(app_->window(), Qt::Key_Back);
        draw();
        QVERIFY(app_->item("Board"));
    }
}

// Name, rating, captured pieces and clock beside each other, however much there is
void TestCoachPhone::playersFitIntoOneLine()
{
    app_->load("[White \"Konstantin Langename-Musterhausen\"]\n[Black \"Bernd\"]\n[WhiteElo \"2850\"]\n[BlackElo \"1790\"]\n[Result \"0-1\"]\n\n"
               "1. e4 {[%clk 0:09:58]} d5 {[%clk 0:09:55]} 2. exd5 Qxd5 3. Nc3 Qxd2+ 4. Bxd2 e5 5. Nb5 Bb4 6. Nxc7+ Ke7 7. Nxa8 Bxd2+ "
               "8. Qxd2 Bh3 9. Qd8+ Ke6 10. Qxb8 Bxg2 11. Bxg2 Nf6 12. Qxb7 Rxa8 13. Qxa8 Ke7 14. Qxa7+ Ke6 "
               "15. Bh3+ {[%clk 1:05:50]} Kd5 {[%clk 1:04:41]} 0-1");
    app_->session()->goToEnd();
    for (const int textSize : {100, 200}) {
        app_->appearance()->setTextSize(textSize);
        for (const QSize size : {QSize(440, 956), QSize(360, 800)}) {
            resize(size, 24, 24);
            app_->session()->goToStart(); // without captured pieces and clocks
            draw();
            for (QQuickItem *row : allIn(app_->item("BoardView"), "PlayerRow"))
                QVERIFY(AppWindow::area(allIn(row, "AppText").constFirst()).left() - AppWindow::area(row).left() < 40);
            app_->session()->goToEnd();
            draw();
            const QList<QQuickItem *> rows = allIn(app_->item("BoardView"), "PlayerRow");
            QCOMPARE(rows.size(), 2);
            for (QQuickItem *row : rows) {
                const QRectF space = AppWindow::area(row).adjusted(-0.5, -0.5, 0.5, 0.5);
                // The name begins right beside the color.
                QVERIFY(AppWindow::area(allIn(row, "AppText").constFirst()).left() - space.left() < 40);
                double end = 0;
                int count = 0;
                for (QQuickItem *text : allIn(row, "AppText")) {
                    const QRectF area = AppWindow::area(text);
                    QVERIFY2(space.contains(area), qPrintable(text->property("text").toString()));
                    QVERIFY2(area.width() >= 10, qPrintable(text->property("text").toString()));
                    QVERIFY2(area.left() >= end - 0.5, qPrintable(text->property("text").toString()));
                    end = area.right();
                    ++count;
                }
                QVERIFY(count >= 2);
                const QList<QQuickItem *> pieces = allIn(row, "BoardPiece");
                // Large text needs the space itself.
                if (textSize == 200 && pieces.isEmpty())
                    continue;
                QVERIFY(pieces.size() >= 4);
                for (QQuickItem *piece : pieces)
                    QVERIFY(space.contains(AppWindow::area(piece)));
                // Not all of them on the same place
                QVERIFY(AppWindow::area(pieces.at(1)).left() - AppWindow::area(pieces.at(0)).left() >= 3);
            }
        }
    }
}

int main(int argc, char **argv)
{
    // Otherwise the window delivers moves of a finger only before it draws the next time.
    qputenv("QML_NO_TOUCH_COMPRESSION", "1");
    return runAppTest<TestCoachPhone>(argc, argv);
}
#include "tst_coach_phone.moc"
