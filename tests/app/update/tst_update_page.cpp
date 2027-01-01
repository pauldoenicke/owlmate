// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "fake_app_github.h"
#include "fake_installer.h"
#include "tests/app/wide_font.h"
#include "update/app_updates.h"

#include <QScopeGuard>

// The page for new versions of the app, used as people do: with clicks on the desktop and taps on the phone
class TestUpdatePage : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void flowWorks_data();
    void flowWorks();
    void unsavedGamesAreAskedAbout();
    void phoneKeepsTheGames();
    void refusalLeadsToThePage();
    void discardWorksByTouch();
    void everythingFits_data();
    void everythingFits();

private:
    void start(const QSize &size, bool phone = false);
    AppUpdates *updates() { return app_->singleton<AppUpdates>("AppUpdates"); }
    // Like a finger or the mouse, wherever the button is on a page that scrolls
    void use(const QString &text);
    // From the settings, as on every system
    void openPage();

    std::unique_ptr<FakeAppGitHub> github_;
    std::unique_ptr<QTemporaryDir> folder_;
    std::unique_ptr<AppWindow> app_;
    FakeInstaller *installer_ = nullptr;
    bool touch_ = false;
};

void TestUpdatePage::init()
{
    QSettings().clear();
    github_ = std::make_unique<FakeAppGitHub>();
    github_->add({.version = "0.2.0", .notes = QStringLiteral("Neu: OwlMate aktualisiert sich selbst.")});
    folder_ = std::make_unique<QTemporaryDir>();
}

void TestUpdatePage::cleanup()
{
    if (app_)
        QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join(u'\n')));
    app_.reset();
    github_.reset();
}

void TestUpdatePage::start(const QSize &size, bool phone)
{
    app_ = phone ? AppWindow::phone() : std::make_unique<AppWindow>();
    touch_ = phone;
    updates()->setSource(github_->settings(folder_->filePath("app-update")));
    installer_ = new FakeInstaller;
    updates()->setInstaller(installer_);
    QVERIFY(app_->open(size));
}

void TestUpdatePage::use(const QString &text)
{
    QQuickItem *button = nullptr;
    QVERIFY(AppWindow::waitUntil([&] {
        button = app_->itemWithText(text);
        return button && button->isVisible() && button->isEnabled();
    }));
    // The page only scrolls to a control that gets the focus.
    button->forceActiveFocus(Qt::TabFocusReason);
    app_->window()->grabWindow();
    const QPoint center = AppWindow::center(button);
    QVERIFY2(app_->window()->contentItem()->contains(center), qPrintable(text));
    if (touch_) {
        static QPointingDevice *finger = QTest::createTouchDevice();
        QTest::touchEvent(app_->window(), finger).press(0, center);
        QTest::touchEvent(app_->window(), finger).release(0, center);
    } else {
        QTest::mouseClick(app_->window(), Qt::LeftButton, {}, center);
    }
    app_->window()->grabWindow();
}

void TestUpdatePage::openPage()
{
    app_->window()->setProperty("view", "appearance");
    use("Nach Updates suchen …");
    QTRY_VERIFY(app_->item("AppUpdatePage"));
    QCOMPARE(app_->window()->property("view").toString(), "appUpdate");
}

void TestUpdatePage::flowWorks_data()
{
    QTest::addColumn<QSize>("size");
    QTest::addColumn<bool>("phone");
    QTest::newRow("desktop") << QSize(1360, 860) << false;
    QTest::newRow("tablet") << QSize(768, 1024) << false;
    QTest::newRow("phone") << QSize(393, 852) << true;
    QTest::newRow("small phone") << QSize(360, 800) << true;
}

void TestUpdatePage::flowWorks()
{
    QFETCH(QSize, size);
    QFETCH(bool, phone);
    start(size, phone);
    openPage();
    // Asked for, so it looks at once.
    QTRY_VERIFY(app_->itemWithText("OwlMate 0.2.0 ist verfügbar. Du hast Version " + updates()->current() + "."));
    QVERIFY(app_->itemWithText("Neu: OwlMate aktualisiert sich selbst."));
    QCOMPARE(github_->searches(), 1);
    use("Nein");
    QVERIFY(!updates()->checksDaily());
    QVERIFY(!updates()->asksForChecks());

    use("OwlMate 0.2.0 laden …");
    QTRY_VERIFY(app_->itemWithText("OwlMate 0.2.0 laden?"));
    // Nothing before the confirmation
    QCOMPARE(github_->storage.requests.size(), 0);
    use("Laden");
    QTRY_VERIFY(app_->itemWithText("OwlMate 0.2.0 ist geladen, Signatur und Prüfsumme stimmen."));
    QVERIFY(installer_->files.isEmpty());
    use("Installieren und neu starten");
    QTRY_COMPARE(installer_->files.size(), 1);
    // The new version runs, so this one ends.
    QTRY_VERIFY(!app_->window()->isVisible());
}

void TestUpdatePage::unsavedGamesAreAskedAbout()
{
    start({1360, 860});
    app_->drag("e2", "e4");
    // Through the menu, as on the desktop
    app_->openMenu("&Datei");
    use("Nach Updates suchen …");
    QTRY_VERIFY(app_->item("AppUpdatePage"));
    use("OwlMate 0.2.0 laden …");
    use("Laden");
    use("Installieren und neu starten");
    QTRY_VERIFY(app_->itemWithText("Vor dem Beenden speichern?"));
    app_->waitForQuestion();
    use("Abbrechen");
    QTRY_VERIFY(!app_->session()->isAsking());
    QTest::qWait(50);
    QVERIFY(installer_->files.isEmpty());
    QVERIFY(app_->window()->isVisible());
    // The move stays.
    QCOMPARE(app_->session()->currentNode(), 1);

    use("Installieren und neu starten");
    QTRY_VERIFY(app_->itemWithText("Verwerfen"));
    app_->waitForQuestion();
    use("Verwerfen");
    QTRY_COMPARE(installer_->files.size(), 1);
    QTRY_VERIFY(!app_->window()->isVisible());
}

void TestUpdatePage::phoneKeepsTheGames()
{
    start({393, 852}, true);
    app_->drag("e2", "e4");
    // If the installation does not end the app, everything stays as it was.
    installer_->result = {InstallResult::Kind::HandedOver};
    openPage();
    use("OwlMate 0.2.0 laden …");
    use("Laden");
    use("Installieren und neu starten");
    QTRY_COMPARE(installer_->files.size(), 1);
    // Stored for the next start instead of asked about
    QVERIFY(!app_->session()->isAsking());
    QTRY_VERIFY(app_->itemWithText("Android fragt jetzt, ob OwlMate 0.2.0 installiert werden soll. Deine Partien und Einstellungen "
                                   "bleiben. Meldet Android einen Fehler, lade die Version von ihrer Seite."));
    QVERIFY(app_->window()->isVisible());
    QCOMPARE(app_->session()->currentNode(), 1);
}

void TestUpdatePage::refusalLeadsToThePage()
{
    github_ = std::make_unique<FakeAppGitHub>();
    // Signed with another key
    const SigningKey other;
    github_->add({.version = "0.2.0", .signer = &other});
    start({393, 852}, true);
    openPage();
    use("OwlMate 0.2.0 laden …");
    use("Laden");
    QTRY_VERIFY(updates()->state() == AppUpdates::Failed);
    app_->window()->grabWindow();
    QVERIFY(app_->itemWithText(updates()->text()));
    QVERIFY(!app_->itemWithText("Installieren und neu starten"));
    QVERIFY(app_->itemWithText("Seite der Version öffnen"));
    QVERIFY(installer_->files.isEmpty());
}

void TestUpdatePage::discardWorksByTouch()
{
    start({393, 852}, true);
    updates()->setChecksDaily(false);
    openPage();
    use("OwlMate 0.2.0 laden …");
    use("Laden");
    QTRY_COMPARE(updates()->state(), AppUpdates::Ready);
    QVERIFY(!app_->itemWithText("Jetzt suchen") || !app_->itemWithText("Jetzt suchen")->isVisible());
    // A newer version came out while this one waited.
    github_->add({.version = "0.3.0"});
    use("Download verwerfen");
    // Asks first, and keeps it without a yes
    QTRY_VERIFY(app_->itemWithText("Download von OwlMate 0.2.0 verwerfen?"));
    QCOMPARE(updates()->state(), AppUpdates::Ready);
    use("Verwerfen");
    QTRY_COMPARE(updates()->state(), AppUpdates::Idle);
    QVERIFY(installer_->files.isEmpty());
    use("Jetzt suchen");
    QTRY_COMPARE(updates()->offered(), "0.3.0");
    use("OwlMate 0.3.0 laden …");
}

void TestUpdatePage::everythingFits_data()
{
    QTest::addColumn<QString>("state");
    for (const char *state : {"question", "offer", "confirmation", "downloading", "ready", "failed", "manual"})
        QTest::newRow(state) << state;
}

void TestUpdatePage::everythingFits()
{
    QFETCH(QString, state);
    if (state == "downloading") {
        github_->add({.version = "0.3.0", .file = QByteArray(300'000, 'd')});
        github_->storageAnswer = [&](const TestRequest &request) {
            TestResponse response = github_->part(request);
            if (request.path.contains(u"AppImage")) {
                response.body.truncate(1000);
                response.stalls = true;
            }
            return response;
        };
    }
    start({1360, 860});
    if (state == "manual")
        updates()->setInstaller(installer_ = new FakeInstaller({InstallWay::Manual, ManualReason::NoWritePermission,
                                                                QStringLiteral("/opt/Programme/OwlMate-Langer-Name.AppImage")}));
    if (state != "question")
        updates()->setChecksDaily(false);
    openPage();
    const QString version = state == "downloading" ? "0.3.0" : "0.2.0";
    QTRY_COMPARE(updates()->offered(), version);
    if (state == "confirmation" || state == "downloading" || state == "ready") {
        use("OwlMate " + version + " laden …");
        if (state != "confirmation")
            use("Laden");
    }
    if (state == "downloading")
        QTRY_COMPARE(updates()->state(), AppUpdates::Downloading);
    if (state == "ready")
        QTRY_COMPARE(updates()->state(), AppUpdates::Ready);
    if (state == "failed") {
        github_->site.stop();
        updates()->check();
        QTRY_COMPARE(updates()->state(), AppUpdates::Failed);
    }

    // As in tst_layout: a bit wider than one of the widest fonts
    const QFont font = QGuiApplication::font();
    QGuiApplication::setFont(wideFont());
    const auto restore = qScopeGuard([&font] { QGuiApplication::setFont(font); });
    for (const int textSize : {100, 200}) {
        app_->appearance()->setTextSize(textSize);
        for (const QSize size : {QSize(1360, 860), QSize(768, 1024), QSize(981, 700), QSize(393, 852), QSize(360, 800), QSize(852, 393)}) {
            app_->resize(size);
            const QByteArray where = QStringLiteral(" at %1 x %2, %3 %").arg(size.width()).arg(size.height()).arg(textSize).toUtf8();
            QQuickItem *page = app_->item("AppUpdatePage");
            QVERIFY2(page, where);
            const double right = AppWindow::area(page).right();
            int buttons = 0;
            QList<QQuickItem *> open{app_->window()->contentItem()};
            while (!open.isEmpty()) {
                QQuickItem *item = open.takeLast();
                if (!item->isVisible())
                    continue;
                open += item->childItems();
                const QString text = item->property("text").toString();
                if (text.isEmpty())
                    continue;
                const QRectF area = AppWindow::area(item);
                QVERIFY2(area.left() >= -1 && area.right() <= size.width() + 1, text.toUtf8() + where);
                if (page->isAncestorOf(item))
                    QVERIFY2(area.right() <= right + 1, text.toUtf8() + where);
                const QVariant contentWidth = item->property("contentWidth");
                if (contentWidth.isValid() && item->property("elide").toInt() == Qt::ElideNone)
                    QVERIFY2(contentWidth.toDouble() <= item->width() + 1, text.toUtf8() + where);
                // Rule H3: big enough for a finger
                if (item->inherits("QQuickAbstractButton") && page->isAncestorOf(item)) {
                    ++buttons;
                    QVERIFY2(item->height() >= 44 - 0.5 && item->width() >= 44 - 0.5, text.toUtf8() + where);
                }
            }
            QVERIFY2(buttons > 0, where);
        }
    }
    app_->appearance()->setTextSize(100);
}

int main(int argc, char **argv)
{
    return runAppTest<TestUpdatePage>(argc, argv);
}
#include "tst_update_page.moc"
