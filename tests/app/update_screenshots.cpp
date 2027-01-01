// SPDX-License-Identifier: GPL-3.0-or-later
#include "update_screenshots.h"

#include "album.h"
#include "update/app_updates.h"
#include "update/fake_app_github.h"
#include "update/fake_installer.h"
#include "update/fake_opener.h"
#include "update/live_container_installer.h"

#include <QQmlProperty>

namespace {

const QList<QSize> kSizes{{1360, 860}, {768, 1024}, {393, 852}, {360, 800}};
const QString kNotes = QStringLiteral("Neu in dieser Version:\n- OwlMate sucht selbst nach neuen Versionen und installiert sie auf einen Klick.\n"
                                      "- Jede Version ist signiert.\n\nBehoben:\n- Der Coach ist auf schmalen Handys besser lesbar.");

class UpdateAlbum
{
public:
    explicit UpdateAlbum(const QString &folder) : album_(folder)
    {
        updates()->setSource(github_.settings(folder_.filePath(QStringLiteral("app-update"))));
        installer_ = new FakeInstaller;
        installer_->answers = false;
        updates()->setInstaller(installer_);
        album_.app().loadExample();
    }

    AppWindow &app() { return album_.app(); }
    FakeAppGitHub &github() { return github_; }
    AppUpdates *updates() { return app().singleton<AppUpdates>("AppUpdates"); }
    // As after a new start of the app, which forgets the loaded version
    void restart() { updates()->setSource(github_.settings(folder_.filePath(QStringLiteral("app-update")))); }
    void setInstaller(FakeInstaller *installer) { updates()->setInstaller(installer_ = installer); }
    void finishInstall(const InstallResult &result) { emit installer_->finished(result); }

    // In light and dark, the largest and a phone also with large text
    void save(const QString &state, const QString &view = QStringLiteral("appUpdate"))
    {
        for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
            for (const int textSize : {100, 200}) {
                for (const QSize &size : textSize == 200 ? QList<QSize>{kSizes.first(), kSizes.at(2)} : kSizes) {
                    album_.setLook(mode, textSize);
                    album_.save(QStringLiteral("app-update-%1%2-%3x%4-%5").arg(state, textSize == 200 ? QStringLiteral("-text200") : QString())
                                    .arg(size.width()).arg(size.height()).arg(QLatin1String(look)), size, view);
                }
            }
        }
        album_.setLook(Appearance::Light);
        app().resize(kSizes.first());
    }
    // The iPhones of rule H5 with status bar and the bar for gestures, in light and dark, also with large text
    void savePhones(const QString &state)
    {
        QQmlProperty margins(app().window(), "SafeArea.additionalMargins", qmlContext(app().window()));
        margins.write(QVariant::fromValue(QMarginsF(0, 62, 0, 34)));
        app().window()->setProperty("phone", true);
        for (const auto &[mode, look] : {std::pair(Appearance::Light, "light"), std::pair(Appearance::Dark, "dark")}) {
            for (const int textSize : {100, 200}) {
                for (const QSize &size : {QSize(393, 852), QSize(440, 956)}) {
                    album_.setLook(mode, textSize);
                    album_.save(QStringLiteral("app-update-%1%2-%3x%4-%5").arg(state, textSize == 200 ? QStringLiteral("-text200") : QString())
                                    .arg(size.width()).arg(size.height()).arg(QLatin1String(look)), size, QStringLiteral("appUpdate"));
                }
            }
        }
        album_.setLook(Appearance::Light);
        margins.write(QVariant::fromValue(QMarginsF()));
        app().window()->setProperty("phone", false);
        app().resize(kSizes.first());
    }
    // The page scrolls to a control with the focus.
    void focus(const QString &text)
    {
        QQuickItem *button = app().itemWithText(text);
        if (!button)
            qFatal("No button %s", qPrintable(text));
        button->forceActiveFocus(Qt::TabFocusReason);
        app().window()->grabWindow();
    }
    void press(const QString &text)
    {
        QQuickItem *button = app().itemWithText(text);
        if (!button)
            qFatal("No button %s", qPrintable(text));
        button->forceActiveFocus(Qt::OtherFocusReason);
        QTest::keyClick(app().window(), Qt::Key_Space);
        app().window()->grabWindow();
    }
    void waitFor(AppUpdates::State state)
    {
        if (!AppWindow::waitUntil([&] { return updates()->state() == state; }))
            qFatal("State %d is not reached: %s", state, qPrintable(updates()->text()));
    }
    void check()
    {
        app().window()->setProperty("view", "appUpdate");
        app().window()->grabWindow();
        updates()->check();
        if (!AppWindow::waitUntil([&] { return !updates()->isBusy(); }))
            qFatal("The search does not end");
    }

private:
    QTemporaryDir folder_;
    FakeAppGitHub github_;
    Album album_;
    FakeInstaller *installer_ = nullptr;
};

} // namespace

void saveAppUpdate(const QString &folder)
{
    UpdateAlbum album(folder);
    FakeAppGitHub &github = album.github();
    album.save(QStringLiteral("question"));
    album.updates()->setChecksDaily(false);
    album.check();
    album.save(QStringLiteral("current"));

    github.listAnswer = TestResponse{.hangs = true};
    album.app().window()->setProperty("view", "appUpdate");
    album.updates()->check();
    album.save(QStringLiteral("checking"));
    album.updates()->cancel();
    github.listAnswer.reset();

    // As large as the real AppImage, which never arrives
    github.add({.version = QStringLiteral("0.2.0"), .file = QByteArray(2'000'000, 'a'), .notes = kNotes});
    github.storageAnswer = [&github](const TestRequest &request) {
        TestResponse response = github.part(request);
        if (request.path.contains(u"AppImage")) {
            response.body.truncate(800'000);
            response.stalls = true;
        }
        return response;
    };
    album.check();
    album.save(QStringLiteral("available"));
    album.save(QStringLiteral("link-in-appearance"), QStringLiteral("appearance"));
    album.app().window()->setProperty("view", "appUpdate");
    album.app().window()->grabWindow();
    album.press(QStringLiteral("OwlMate 0.2.0 laden …"));
    album.save(QStringLiteral("confirmation"));
    album.press(QStringLiteral("Laden"));
    if (!AppWindow::waitUntil([&] { return album.updates()->progress() > 0.3; }))
        qFatal("The download does not begin");
    album.save(QStringLiteral("downloading"));
    album.updates()->cancel();
    github.storageAnswer = {};
    album.updates()->download();
    album.waitFor(AppUpdates::Ready);
    album.save(QStringLiteral("ready"));
    // Far from the button that installs, and asked about first
    album.focus(QStringLiteral("Download verwerfen"));
    album.save(QStringLiteral("discard"));
    album.press(QStringLiteral("Download verwerfen"));
    album.save(QStringLiteral("discard-question"));
    QTest::keyClick(album.app().window(), Qt::Key_Escape);
    album.updates()->install();
    album.save(QStringLiteral("installing"));
    album.finishInstall({InstallResult::Kind::Failed, {UpdateError::Code::StartFailed}});
    album.save(QStringLiteral("start-failed"));

    // A release whose signature is listed, but missing. Without one at all, it would not be offered.
    github.releases = {};
    github.add({.version = QStringLiteral("0.3.0"), .notes = kNotes});
    github.files.remove(QStringLiteral("v0.3.0/") + kSignatureName);
    album.restart();
    album.setInstaller(new FakeInstaller);
    album.check();
    album.updates()->download();
    album.waitFor(AppUpdates::Failed);
    album.save(QStringLiteral("unsigned"));

    // The iPhone, and an AppImage in a folder without the right to write
    album.setInstaller(new FakeInstaller({InstallWay::Manual, ManualReason::NotPossible}));
    album.check();
    album.save(QStringLiteral("iphone"));
    album.setInstaller(new FakeInstaller({InstallWay::Manual, ManualReason::NoWritePermission, QStringLiteral("/opt/OwlMate.AppImage")}));
    album.save(QStringLiteral("no-write-permission"));

    // The iPhone inside LiveContainer, in both of its modes
    {
        const QTemporaryDir place;
        const QString lcHome = place.filePath(QStringLiteral("LiveContainer"));
        const QString documents = lcHome + QStringLiteral("/Documents/Data/Application/1A2B3C4D-AAAA-BBBB-CCCC-DDDDEEEEFFFF/Documents");
        QDir().mkpath(documents);
        FakeOpener opener;
        github.releases = {};
        github.files.clear();
        github.end = QStringLiteral("ios-unsigniert.ipa");
        github.add({.version = QStringLiteral("0.5.0"), .notes = kNotes});
        for (const bool multitask : {true, false}) {
            const QString mode = multitask ? QStringLiteral("livecontainer-multitask") : QStringLiteral("livecontainer-files");
            opener.opens = true;
            album.restart();
            album.updates()->setInstaller(createIosInstaller(lcHome, multitask ? place.filePath(QStringLiteral("LiveProcess")) : QString(),
                                                             documents, QStringLiteral("0.1.0"), opener.function(), nullptr));
            album.check();
            album.updates()->download();
            album.waitFor(AppUpdates::Ready);
            album.savePhones(mode + QStringLiteral("-ready"));
            album.updates()->install();
            album.waitFor(AppUpdates::Installed);
            album.savePhones(mode + (multitask ? QStringLiteral("-handed-over") : QStringLiteral("-prepared")));
            opener.opens = false;
            album.updates()->install();
            album.waitFor(AppUpdates::Failed);
            album.savePhones(mode + QStringLiteral("-refused"));
            album.updates()->discard();
        }
        // A shared app, whose files are not in Files
        album.restart();
        album.updates()->setInstaller(createIosInstaller(lcHome, {}, place.filePath(QStringLiteral("group/Documents")), QStringLiteral("0.1.0"),
                                                         opener.function(), nullptr));
        album.check();
        album.savePhones(QStringLiteral("livecontainer-shared"));
        github.end = FakeAppGitHub::kEnd;
    }

    // After a search that nobody waited for
    album.setInstaller(new FakeInstaller);
    album.updates()->dailyCheck().setEnabled(true);
    album.updates()->dailyCheck().setClock([] { return QDateTime::currentDateTimeUtc().addDays(3); });
    github.releases = {};
    github.add({.version = QStringLiteral("0.4.0"), .notes = kNotes});
    album.app().window()->setProperty("view", "analysis");
    emit album.updates()->dailyCheck().woken();
    if (!AppWindow::waitUntil([&] { return !album.updates()->notice().isEmpty(); }))
        qFatal("No notice");
    album.save(QStringLiteral("notice"), QStringLiteral("analysis"));
    qWarning().noquote() << album.app().errors().join(u'\n');
}
