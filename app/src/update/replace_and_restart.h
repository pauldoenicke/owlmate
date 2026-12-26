// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "releases/update_error.h"

#include <QDeadlineTimer>
#include <QObject>
#include <QProcessEnvironment>
#include <QTimer>

#include <chrono>
#include <functional>
#include <optional>

// Puts a new version in the place of the running one and starts it. The old one stays beside it until the new one
// reports that its window is there, see confirmUpdatedStart(). If that does not happen in time, the new one is ended
// and the old one comes back.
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
        // Asked before the old version is moved and while the new one starts. If it says yes, the old one stays.
        std::function<bool()> locked = {};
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
    bool isLocked() const { return plan_.locked && plan_.locked(); }

    QString marker_;
    qint64 pid_ = 0; // of the new version, as long as it may run beside this one
    QTimer poll_;
    QDeadlineTimer deadline_;
};
