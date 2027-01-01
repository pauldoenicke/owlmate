// SPDX-License-Identifier: GPL-3.0-or-later
#include "app_window.h"
#include "fake_app_github.h"
#include "fake_opener.h"
#include "update/app_updates.h"
#include "update/live_container_installer.h"
#include "wide_font.h"

#include <QDir>
#include <QQmlProperty>
#include <QScopeGuard>

// The page for new versions of the app on an iPhone inside LiveContainer, by tap, in both modes of LiveContainer and
// outside of it
class TestLiveContainerPage : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void outsideOnlyTheLink();
    void multitaskHandsOverByTap_data();
    void multitaskHandsOverByTap();
    void multitaskRefusalLeadsToThePage();
    void normalModeGoesThroughFiles_data();
    void normalModeGoesThroughFiles();
    void normalModeRefusalKeepsTheFile();
    void sharedAppGetsOnlyTheLink();
    void everythingFits_data();
    void everythingFits();

private:
    void start(const QSize &size, const QString &lcHome, const QString &lpHome, const QString &documents = {});
    AppUpdates *updates() { return app_->singleton<AppUpdates>("AppUpdates"); }
    void use(const QString &text);
    void openPageAndLoad();
    QString documents() const { return folder_->filePath("LC/Documents/Data/Application/1A2B3C4D-AAAA-BBBB-CCCC-DDDDEEEEFFFF/Documents"); }
    QString lcHome() const { return folder_->filePath("LC"); }

    std::unique_ptr<FakeAppGitHub> github_;
    std::unique_ptr<QTemporaryDir> folder_;
    std::unique_ptr<AppWindow> app_;
    FakeOpener opener_;
};

namespace {

const QString kFilesSteps = QStringLiteral("OwlMate 0.2.0 ist geprüft und liegt in der App „Dateien“ unter „LiveContainer › Data › "
                                           "Application › 1A2B3C4D… › Documents“. Wechsle zu LiveContainer, tippe dort auf das Plus "
                                           "oben links und „IPA-Datei installieren“, wähle die Datei und ersetze die vorhandene "
                                           "App. Deine Partien und Einstellungen bleiben.");
const QString kHandedOver = QStringLiteral("LiveContainer fragt jetzt, ob es OwlMate durch Version 0.2.0 ersetzen soll. Wähle dort die "
                                           "vorhandene App und nicht „Neu installieren“. Schließe OwlMate danach und starte es in "
                                           "LiveContainer neu. Deine Partien und Einstellungen bleiben. Erscheint keine Frage, wechsle "
                                           "zu LiveContainer oder tippe noch einmal auf „An LiveContainer übergeben“.");

} // namespace

void TestLiveContainerPage::init()
{
    QSettings().clear();
    github_ = std::make_unique<FakeAppGitHub>();
    github_->end = QStringLiteral("ios-unsigniert.ipa");
    github_->add({.version = "0.2.0", .notes = QStringLiteral("Neu: OwlMate aktualisiert sich in LiveContainer.")});
    folder_ = std::make_unique<QTemporaryDir>();
    QVERIFY(QDir().mkpath(documents()));
    opener_ = {};
}

void TestLiveContainerPage::cleanup()
{
    if (app_)
        QVERIFY2(app_->errors().isEmpty(), qPrintable(app_->errors().join(u'\n')));
    app_.reset();
    github_.reset();
}

void TestLiveContainerPage::start(const QSize &size, const QString &lcHome, const QString &lpHome, const QString &documents)
{
    app_ = AppWindow::phone();
    // The status bar and the bar for gestures of an iPhone
    QQmlProperty margins(app_->window(), "SafeArea.additionalMargins", qmlContext(app_->window()));
    QVERIFY(margins.write(QVariant::fromValue(QMarginsF(0, 62, 0, 34))));
    updates()->setSource(github_->settings(folder_->filePath("app-update")));
    updates()->setInstaller(createIosInstaller(lcHome, lpHome, documents.isEmpty() ? this->documents() : documents, "0.1.0",
                                               opener_.function(), nullptr));
    updates()->setChecksDaily(false);
    QVERIFY(app_->open(size));
}

void TestLiveContainerPage::use(const QString &text)
{
    QQuickItem *button = nullptr;
    QVERIFY2(AppWindow::waitUntil([&] {
        button = app_->itemWithText(text);
        return button && button->isVisible() && button->isEnabled();
    }), qPrintable(text));
    // The page only scrolls to a control that gets the focus, and only to where the layout has put it.
    app_->window()->grabWindow();
    button->forceActiveFocus(Qt::TabFocusReason);
    app_->window()->grabWindow();
    const QPoint center = AppWindow::center(button);
    QVERIFY2(app_->window()->contentItem()->contains(center), qPrintable(text));
    static QPointingDevice *finger = QTest::createTouchDevice();
    QTest::touchEvent(app_->window(), finger).press(0, center);
    QTest::touchEvent(app_->window(), finger).release(0, center);
    app_->window()->grabWindow();
}

void TestLiveContainerPage::openPageAndLoad()
{
    app_->window()->setProperty("view", "appearance");
    use("Nach Updates suchen …");
    QTRY_VERIFY(app_->item("AppUpdatePage"));
    use("OwlMate 0.2.0 laden …");
    use("Laden");
    QTRY_VERIFY(app_->itemWithText("OwlMate 0.2.0 ist geladen, Signatur und Prüfsumme stimmen."));
}

void TestLiveContainerPage::outsideOnlyTheLink()
{
    start({393, 852}, {}, {});
    app_->window()->setProperty("view", "appearance");
    use("Nach Updates suchen …");
    QTRY_COMPARE(updates()->offered(), "0.2.0");
    // As before this work package
    QCOMPARE(updates()->way(), AppUpdates::Manual);
    QCOMPARE(updates()->manualText(), "Auf diesem Gerät kann sich OwlMate nicht selbst aktualisieren. Lade die neue Version von ihrer "
                                      "Seite und installiere sie wie die erste. Deine Partien und Einstellungen bleiben.");
    QTRY_VERIFY(app_->itemWithText(updates()->manualText()));
    QVERIFY(app_->itemWithText("Seite der Version öffnen"));
    QVERIFY(!updates()->canDownload());
    QQuickItem *load = app_->itemWithText("OwlMate 0.2.0 laden …");
    QVERIFY(!load || !load->isVisible());
    QCOMPARE(github_->storage.requests.size(), 0);
    QVERIFY(opener_.urls.isEmpty());
}

void TestLiveContainerPage::multitaskHandsOverByTap_data()
{
    QTest::addColumn<QSize>("size");
    QTest::newRow("iPhone 16") << QSize(393, 852);
    QTest::newRow("iPhone 16 Pro Max") << QSize(440, 956);
}

void TestLiveContainerPage::multitaskHandsOverByTap()
{
    QFETCH(QSize, size);
    start(size, lcHome(), folder_->filePath("LP"));
    openPageAndLoad();
    QVERIFY(opener_.urls.isEmpty());
    use("An LiveContainer übergeben");
    QTRY_VERIFY(app_->itemWithText(kHandedOver));
    QCOMPARE(opener_.urls.size(), 1);
    // The checked file in app-update/, not the address on GitHub
    QCOMPARE(opener_.urls.first(), liveContainerInstallUrl(folder_->filePath("app-update/OwlMate-0.2.0-ios-unsigniert.ipa")));
    QVERIFY(app_->window()->isVisible());
    // As after Android: once more, or discard
    use("An LiveContainer übergeben");
    QTRY_COMPARE(opener_.urls.size(), 2);
    use("Download verwerfen");
    use("Verwerfen");
    QTRY_COMPARE(updates()->state(), AppUpdates::Idle);
    QVERIFY(!QFile::exists(folder_->filePath("app-update/OwlMate-0.2.0-ios-unsigniert.ipa")));
}

void TestLiveContainerPage::multitaskRefusalLeadsToThePage()
{
    opener_.opens = false;
    start({393, 852}, lcHome(), folder_->filePath("LP"));
    openPageAndLoad();
    use("An LiveContainer übergeben");
    QTRY_COMPARE(updates()->state(), AppUpdates::Failed);
    QTRY_VERIFY(app_->itemWithText("LiveContainer lässt sich nicht öffnen. Lade OwlMate 0.2.0 von der Seite der Version und installiere "
                                   "die Datei in LiveContainer mit dem Plus oben links und „IPA-Datei installieren“."));
    QVERIFY(app_->itemWithText("Seite der Version öffnen")->isVisible());
    // Trying again needs no new download.
    opener_.opens = true;
    use("An LiveContainer übergeben");
    QTRY_VERIFY(app_->itemWithText(kHandedOver));
}

void TestLiveContainerPage::normalModeGoesThroughFiles_data()
{
    multitaskHandsOverByTap_data();
}

void TestLiveContainerPage::normalModeGoesThroughFiles()
{
    QFETCH(QSize, size);
    start(size, lcHome(), {});
    openPageAndLoad();
    use("In „Dateien“ bereitlegen");
    QTRY_VERIFY(app_->itemWithText(kFilesSteps));
    QVERIFY(opener_.urls.isEmpty());
    const QString copy = documents() + "/OwlMate-0.2.0-ios-unsigniert.ipa";
    QVERIFY(QFile::exists(copy));
    QVERIFY(updates()->opensLiveContainer());
    // Instead of a second button that prepares it once more
    QQuickItem *prepare = app_->itemWithText("In „Dateien“ bereitlegen");
    QVERIFY(!prepare || !prepare->isVisible());
    use("Zu LiveContainer wechseln");
    QTRY_COMPARE(opener_.urls, QByteArrayList{"livecontainer://livecontainer-launch?bundle-name=ui"});
    QTRY_COMPARE(updates()->state(), AppUpdates::Installed);
    QVERIFY(app_->itemWithText(kFilesSteps));
    QVERIFY(QFile::exists(copy));

    // Discarded, the copy in Files goes as well.
    use("Download verwerfen");
    use("Verwerfen");
    QTRY_COMPARE(updates()->state(), AppUpdates::Idle);
    QVERIFY(!QFile::exists(copy));
    QVERIFY(!updates()->opensLiveContainer());
}

void TestLiveContainerPage::normalModeRefusalKeepsTheFile()
{
    opener_.opens = false;
    start({393, 852}, lcHome(), {});
    openPageAndLoad();
    use("In „Dateien“ bereitlegen");
    QTRY_VERIFY(updates()->opensLiveContainer());
    use("Zu LiveContainer wechseln");
    QTRY_VERIFY(app_->itemWithText("LiveContainer lässt sich nicht öffnen. Öffne LiveContainer selbst und installiere die Datei aus "
                                   "„Dateien“ unter „LiveContainer › Data › Application › 1A2B3C4D… › Documents“ mit dem Plus oben "
                                   "links und „IPA-Datei installieren“."));
    QVERIFY(QFile::exists(documents() + "/OwlMate-0.2.0-ios-unsigniert.ipa"));
    QVERIFY(app_->itemWithText("Zu LiveContainer wechseln")->isVisible());
}

void TestLiveContainerPage::sharedAppGetsOnlyTheLink()
{
    start({393, 852}, lcHome(), {}, folder_->filePath("group/LiveContainer/Data/Application/1A2B/Documents"));
    app_->window()->setProperty("view", "appearance");
    use("Nach Updates suchen …");
    QTRY_COMPARE(updates()->offered(), "0.2.0");
    QVERIFY(!updates()->canDownload());
    QTRY_VERIFY(app_->itemWithText(updates()->manualText()));
    QVERIFY(updates()->manualText().startsWith("OwlMate läuft in LiveContainer als geteilte App"));
    QVERIFY(app_->itemWithText("Seite der Version öffnen"));
}

void TestLiveContainerPage::everythingFits_data()
{
    QTest::addColumn<QString>("state");
    for (const char *state : {"multitask-ready", "multitask-handed-over", "multitask-refused", "files-ready", "files-prepared",
                              "files-refused", "shared"})
        QTest::newRow(state) << state;
}

void TestLiveContainerPage::everythingFits()
{
    QFETCH(QString, state);
    opener_.opens = !state.endsWith("refused");
    if (state == "shared")
        start({393, 852}, lcHome(), {}, folder_->filePath("group/LiveContainer/Data/Application/1A2B/Documents"));
    else
        start({393, 852}, lcHome(), state.startsWith("multitask") ? folder_->filePath("LP") : QString());
    if (state == "shared") {
        app_->window()->setProperty("view", "appearance");
        use("Nach Updates suchen …");
        QTRY_COMPARE(updates()->offered(), "0.2.0");
    } else {
        openPageAndLoad();
    }
    if (state.startsWith("multitask") && state != "multitask-ready") {
        use("An LiveContainer übergeben");
        QTRY_VERIFY(!updates()->isBusy());
    }
    if (state == "files-prepared" || state == "files-refused") {
        use("In „Dateien“ bereitlegen");
        QTRY_VERIFY(updates()->opensLiveContainer());
        if (state == "files-refused") {
            use("Zu LiveContainer wechseln");
            QTRY_COMPARE(updates()->state(), AppUpdates::Failed);
        }
    }

    // As in tst_update_page: a bit wider than one of the widest fonts
    const QFont font = QGuiApplication::font();
    QGuiApplication::setFont(wideFont());
    const auto restore = qScopeGuard([&font] { QGuiApplication::setFont(font); });
    for (const int textSize : {100, 200}) {
        app_->appearance()->setTextSize(textSize);
        for (const QSize size : {QSize(393, 852), QSize(440, 956)}) {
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
    return runAppTest<TestLiveContainerPage>(argc, argv);
}
#include "tst_live_container_page.moc"
