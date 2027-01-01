// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "update/app_installer.h"
#include "update/app_release.h"
#include "update/app_updater.h"
#include "update/daily_check.h"

#include <QObject>
#include <QQmlEngine>
#include <QUrl>

#include <memory>
#include <optional>

class GameAnalysis;
class Presentation;

// Finds newer versions of the app, loads and checks them and installs them on a click, and tells about all of it in
// German. Never during a game against a friend or a presentation. Not part of the browser version.
class AppUpdates : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(State state READ state NOTIFY changed FINAL)
    // Something is going on that the user has asked for. A quiet search does not count.
    Q_PROPERTY(bool busy READ isWaitedFor NOTIFY changed FINAL)
    Q_PROPERTY(QString current READ current CONSTANT FINAL)
    // Newer version, empty if there is none or nobody has looked yet
    Q_PROPERTY(QString offered READ offered NOTIFY changed FINAL)
    Q_PROPERTY(QString offeredSize READ offeredSize NOTIFY changed FINAL)
    // What is new, as the release says. Plain text, at most a few thousand characters
    Q_PROPERTY(QString notes READ notes NOTIFY changed FINAL)
    // Of the offered version, or the list of all versions
    Q_PROPERTY(QUrl page READ page NOTIFY changed FINAL)
    Q_PROPERTY(Way way READ way NOTIFY changed FINAL)
    // The offered version can be loaded here.
    Q_PROPERTY(bool canDownload READ canDownload NOTIFY changed FINAL)
    // Why only the page of the release helps, empty otherwise
    Q_PROPERTY(QString manualText READ manualText NOTIFY changed FINAL)
    // The checked file is there, and nothing has been done with it yet.
    Q_PROPERTY(bool readyToInstall READ isReadyToInstall NOTIFY changed FINAL)
    // A loaded version waits and can be deleted.
    Q_PROPERTY(bool canDiscard READ canDiscard NOTIFY changed FINAL)
    // The new version has started in its own window, while this one stays for a game or a presentation.
    Q_PROPERTY(bool runsElsewhere READ runsElsewhere NOTIFY changed FINAL)
    // for the button that installs
    Q_PROPERTY(QString installText READ installText NOTIFY changed FINAL)
    // What an interrupted download has left behind, empty if nothing
    Q_PROPERTY(QString downloadedSize READ downloadedSize NOTIFY changed FINAL)
    // What is going on, or what went wrong if the state is Failed
    Q_PROPERTY(QString text READ text NOTIFY textChanged FINAL)
    // Of the download, from 0 to 1
    Q_PROPERTY(double progress READ progress NOTIFY textChanged FINAL)
    Q_PROPERTY(QString lastCheckText READ lastCheckText NOTIFY changed FINAL)
    Q_PROPERTY(bool checksDaily READ checksDaily WRITE setChecksDaily NOTIFY checksDailyChanged FINAL)
    // The user has not decided yet whether to look automatically.
    Q_PROPERTY(bool asksForChecks READ asksForChecks NOTIFY checksDailyChanged FINAL)
    // The checked file waits in Files, and the button switches to LiveContainer.
    Q_PROPERTY(bool opensLiveContainer READ opensLiveContainer NOTIFY changed FINAL)
    // during a game against a friend or a presentation
    Q_PROPERTY(bool blocked READ isBlocked NOTIFY changed FINAL)
    // A quiet search has found a version that the user has not seen yet. Empty otherwise
    Q_PROPERTY(QString notice READ notice NOTIFY changed FINAL)

public:
    enum State { Idle, Checking, Downloading, Verifying, Ready, Installing, Installed, Failed };
    Q_ENUM(State)
    enum Way { Replace, Installer, System, OpenPackage, LiveContainer, LiveContainerFiles, Manual };
    Q_ENUM(Way)

    // Both may be missing in tests, otherwise they must outlive this object.
    AppUpdates(GameAnalysis *analysis, Presentation *presentation, QObject *parent = nullptr);
    ~AppUpdates() override;
    static AppUpdates *create(QQmlEngine *engine, QJSEngine *);
    // For the tests: another server and another way to install, which this object then owns
    void setSource(const AppUpdateSettings &source);
    void setInstaller(AppInstaller *installer);
    DailyCheck &dailyCheck() { return daily_; }

    State state() const { return state_; }
    bool isWaitedFor() const { return isBusy() && !quiet_; }
    bool isBusy() const;
    QString current() const;
    QString offered() const { return offer_ ? offer_->version : QString(); }
    QString offeredSize() const;
    QString notes() const;
    QUrl page() const { return appReleasePage(offer_ ? offer_->tag : QString()); }
    Way way() const;
    bool canDownload() const;
    QString manualText() const;
    QString installText() const;
    bool isReadyToInstall() const;
    bool canDiscard() const;
    bool runsElsewhere() const { return runsElsewhere_; }
    bool opensLiveContainer() const;
    QString downloadedSize() const;
    QString text() const;
    double progress() const;
    QString lastCheckText() const;
    bool checksDaily() const { return daily_.isEnabled(); }
    bool asksForChecks() const { return daily_.isAsking(); }
    void setChecksDaily(bool checks);
    bool isBlocked() const;
    QString notice() const;

    Q_INVOKABLE void check();
    Q_INVOKABLE void download();
    Q_INVOKABLE void cancel();
    // Only after the user has decided about every unsaved game. Ends with installEnded(). With LiveContainer in normal
    // mode, the first call puts the file into Files, and every further one switches to LiveContainer.
    Q_INVOKABLE void install();
    Q_INVOKABLE void dismissNotice();
    // Deletes the loaded version that waits, for example to look for a newer one.
    Q_INVOKABLE void discard();
    // Looks for a new version if the user wants that and the last time was more than a day ago.
    void checkIfDue();

signals:
    void changed();
    void textChanged();
    void checksDailyChanged();
    // quits: the new version or its installation runs, and the app has to end now. Otherwise the app goes on.
    void installEnded(bool quits);

private:
    void connectUpdater();
    void startCheck(bool quietly);
    void setState(State state, const QString &problem = {});
    void handleFailure(const UpdateError &error);
    void finishInstall(const InstallResult &result);
    void updateBlock();
    // What the user does in LiveContainer with the file in Files
    QString filesSteps() const;

    GameAnalysis *const analysis_;
    Presentation *const presentation_;
    std::unique_ptr<AppUpdater> updater_;
    std::unique_ptr<AppInstaller> installer_;
    DailyCheck daily_{QStringLiteral("appUpdate")};
    State state_ = Idle;
    QString problem_;
    std::optional<AppRelease> offer_;
    qint64 downloaded_ = 0;
    int percent_ = 0;
    bool quiet_ = false; // Nobody has asked for this search.
    bool foundQuietly_ = false; // The offer comes from a search that nobody has asked for.
    bool wasBlocked_ = false;
    // The new version runs in its own window, so a search would offer it, and its file is no longer needed.
    bool runsElsewhere_ = false;
    bool switching_ = false; // to LiveContainer, with the file that waits in Files
};
