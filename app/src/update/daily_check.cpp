// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/daily_check.h"

#include <QSettings>

#include <chrono>

using namespace std::chrono_literals;

namespace {

constexpr auto kFirstCheck = 10s; // The start of the app comes first.
constexpr auto kPause = 1h;

} // namespace

DailyCheck::DailyCheck(const QString &group, QObject *parent)
    : QObject(parent), enabledKey_(group + QStringLiteral("/checksDaily")), lastKey_(group + QStringLiteral("/lastCheck"))
{
    const QSettings stored;
    asking_ = !stored.contains(enabledKey_);
    enabled_ = stored.value(enabledKey_, false).toBool();
    last_ = stored.value(lastKey_).toDateTime();
    connect(&timer_, &QTimer::timeout, this, [this] {
        timer_.start(kPause);
        emit woken();
    });
}

bool DailyCheck::setEnabled(bool enabled)
{
    if (!asking_ && enabled == enabled_)
        return false;
    asking_ = false;
    enabled_ = enabled;
    QSettings().setValue(enabledKey_, enabled);
    emit changed();
    return true;
}

void DailyCheck::remember()
{
    last_ = now_();
    QSettings().setValue(lastKey_, last_);
}

bool DailyCheck::isDue() const
{
    const QDateTime now = now_();
    return enabled_ && !(last_.isValid() && last_ <= now && last_ > now.addDays(-1));
}

void DailyCheck::start()
{
    timer_.start(kFirstCheck);
}
