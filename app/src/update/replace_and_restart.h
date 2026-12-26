// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "releases/update_error.h"

#include <QDeadlineTimer>
#include <QObject>
#include <QProcessEnvironment>
#include <QTimer>

#include <chrono>
#include <optional>

// Puts a new version in the place of the running one and starts it. The old one stays beside it until the new one
// reports that its window is there, see confirmUpdatedStart(). If that does not happen in time, the old one comes back.
// For a file such as the AppImage and for a folder such as OwlMate.app.
class ReplaceAndRestart : public QObject
{
    Q_OBJECT

public:
    struct Plan {
        QString target; // what runs now
        QString prepared; // the new version, in the same folder as target, so that renaming cannot fail halfway
        QString program; // what to start once the new version is in place, target itself or a file inside it
        QString markerFolder; // for the file that the new version creates
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        std::chrono::milliseconds startTimeout{30'000};
    };

    explicit ReplaceAndRestart(const Plan &plan, QObject *parent = nullptr);

    // Ends with finished() after returning.
    void run();

    // Where the old version waits
    static QString oldPath(const QString &target);

signals:
    // Empty if the new version runs. Otherwise the old version is back in its place.
    void finished(const std::optional<UpdateError> &error);

private:
    void look();
    void rollBack(const UpdateError &error);

    const Plan plan_;
    QString marker_;
    QTimer poll_;
    QDeadlineTimer deadline_;
};
