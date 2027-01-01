// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "releases/update_error.h"

#include <QByteArray>
#include <QObject>
#include <QString>

#include <functional>

// How this system gets a new version of the app
enum class InstallWay {
    Replace, // The app replaces itself and starts the new version.
    Installer, // starts the installation program, while the app ends
    System, // hands the package to the system, which asks the user
    OpenPackage, // opens the package and explains the steps
    LiveContainer, // hands the package to LiveContainer, which asks the user
    LiveContainerFiles, // puts the package into Files for LiveContainer and switches to it on request
    Manual, // Only the page of the release helps.
};

// Why only the page of the release helps
enum class ManualReason {
    None,
    NotPackaged, // for example started from a build folder and not as an AppImage
    NoWritePermission,
    NotPossible, // The system does not allow it, as on the iPhone.
    SharedInLiveContainer, // a shared app in LiveContainer outside multitask mode, whose files are not in Files
};

struct InstallSupport {
    InstallWay way = InstallWay::Manual;
    ManualReason reason = ManualReason::NotPossible;
    QString place = {}; // what would be replaced, for the messages
};

struct InstallResult {
    enum class Kind {
        Quit, // The new version or its installation runs, the app has to end now.
        HandedOver, // The system asks the user, and the app may go on.
        NeedsPermission, // The user first has to allow installing in the settings of the system.
        ManualSteps, // The package is open, and the user has to finish by hand.
        Failed, // Nothing has changed.
    };
    Kind kind;
    UpdateError error = {UpdateError::Code::CannotWrite};
};

// Installs a checked file in the way of this system. Platform code stays behind this, so the rest can be tested on
// every system.
class AppInstaller : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    virtual InstallSupport support() const = 0;
    // Ends with finished() after returning. sha256: what the file must contain, for every copy that is made of it
    virtual void install(const QString &file, const QByteArray &sha256) = 0;
    // Asked right before every step that cannot be taken back, for example while a game against a friend begins. As
    // long as it says yes, nothing is started or replaced.
    void setLockCheck(std::function<bool()> locked) { locked_ = std::move(locked); }

    // A second step in another app, as with LiveContainer: after install() has put the file there, this opens the app
    // that installs it. Also ends with finished() after returning.
    virtual bool canOpenInstallerApp() const { return false; }
    virtual void openInstallerApp();
    // Deletes what install() has put elsewhere, when the user discards the download.
    virtual void discardCopies() {}

protected:
    bool isLocked() const { return locked_ && locked_(); }
    // Checks the file once more and the lock, right before a program of the system gets the file, which happens long
    // after the download was checked. Then runs start, otherwise ends with finished(Failed).
    void startChecked(const QString &file, const QByteArray &sha256, std::function<void()> start);

signals:
    void finished(const InstallResult &result);

private:
    std::function<bool()> locked_;
};

// The installer of this system
AppInstaller *createAppInstaller(QObject *parent);
