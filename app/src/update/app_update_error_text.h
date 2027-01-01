// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "releases/update_error.h"

#include <QString>

// What went wrong with a new version of the app and what the user can do, in German
QString appUpdateErrorText(const UpdateError &error, const QString &version);
