// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QTimer>

#include <functional>

// Whether the app may look for something new on its own, at most once a day. The user is asked once. Without an
// answer, it never looks. Shared by the updates of Stockfish and of the app, each with its own group of settings.
class DailyCheck : public QObject
{
    Q_OBJECT

public:
    using Clock = std::function<QDateTime()>;

    // group: where the settings are, for example "stockfish"
    explicit DailyCheck(const QString &group, QObject *parent = nullptr);

    // For the tests
    void setClock(Clock now) { now_ = std::move(now); }
    QDateTime now() const { return now_(); }

    bool isEnabled() const { return enabled_; }
    // The user has not decided yet.
    bool isAsking() const { return asking_; }
    // The answer of the user. Returns whether anything has changed.
    bool setEnabled(bool enabled);

    // Of the last search that has reached GitHub, invalid if there was none
    QDateTime last() const { return last_; }
    void remember();
    // Enabled, and the last search was more than a day ago. A time in the future comes from a wrong clock.
    bool isDue() const;

    // Starts waking up: first soon after the start of the app, then every hour.
    void start();

signals:
    void changed();
    // Time to look whether a search is due
    void woken();

private:
    const QString enabledKey_;
    const QString lastKey_;
    Clock now_ = [] { return QDateTime::currentDateTimeUtc(); };
    bool enabled_ = false;
    bool asking_ = true;
    QDateTime last_;
    QTimer timer_;
};
