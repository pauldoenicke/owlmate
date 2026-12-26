// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "releases/update_error.h"

#include <QObject>
#include <QString>

// How this system gets a new version of the app
enum class InstallWay {
    Replace, // The app replaces itself and starts the new version.
    Installer, // starts the installation program, while the app ends
    System, // hands the package to the system, which asks the user
    OpenPackage, // opens the package and explains the steps
    Manual, // Only the page of the release helps.
};

// Why only the page of the release helps
enum class ManualReason {
    None,
    NotPackaged, // for example started from a build folder and not as an AppImage
    NoWritePermission,
    NotPossible, // The system does not allow it, as on the iPhone.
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

signals:
    void finished(const InstallResult &result);
};

// The installer of this system
AppInstaller *createAppInstaller(QObject *parent);
