// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>

// The old version starts the new one with this variable, which names a file that does not exist yet. The new version
// creates it as soon as its window is there, so the old one knows that it may end. See ReplaceAndRestart.
inline constexpr char kUpdateStartVariable[] = "OWLMATE_UPDATE_STARTED";

// Called once the window of the app is there. Does nothing if the app was started otherwise.
void confirmUpdatedStart();
