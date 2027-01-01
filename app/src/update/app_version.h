// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// Versions as releases of the app have them: 1.2.3, or with a pre-release such as 1.2.3-rc.1, see semver.org.
bool isAppVersion(const QString &version);
// Strictly newer. False if either one is no version, so that nothing unknown is offered.
bool isNewerAppVersion(const QString &version, const QString &than);
