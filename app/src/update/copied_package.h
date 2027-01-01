// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "releases/update_error.h"

#include <QByteArray>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>

class QThread;

// Copies a file in a thread of its own and checks that the copy has the checksum, so that no other file than the
// checked one can end up in the place of the app. The callback runs in the thread of the context, not at all once that
// is deleted.
void copyChecked(const QString &from, const QString &to, const QByteArray &sha256, QObject *context,
                 std::function<void(const std::optional<UpdateError> &error)> callback);

// Checks in a thread of its own that the file still has the checksum, the same way.
void checkPackage(const QString &file, const QByteArray &sha256, QObject *context,
                  std::function<void(const std::optional<UpdateError> &error)> callback);
