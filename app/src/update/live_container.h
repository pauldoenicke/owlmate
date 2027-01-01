// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>

// LiveContainer runs iOS apps inside its own app and signs them itself. What OwlMate can do there depends on the mode,
// see "New versions of the app" in docs/architecture.md. All of this is plain C++, so that it is tested on every
// system. Only ios_url_opener.mm talks to iOS.

enum class LiveContainerMode {
    None, // not inside LiveContainer
    Normal, // in the process of LiveContainer itself, which refuses installations while an app runs
    Multitask, // in the extension LiveProcess, while LiveContainer itself shows its list of apps
};

// LiveContainer sets LC_HOME_PATH to its own home folder before it starts an app, in LiveContainerMain
// (LiveContainer/LCBootstrap.m:757) and in LCRunGuestExtension for LiveProcess (LCBootstrap.m:282). Only LiveProcess
// also sets LP_HOME_PATH (LCBootstrap.m:281). Both names are read from the environment by the caller. A value that is
// not an absolute path counts as missing, so a stray variable never leads to a handover.
LiveContainerMode liveContainerMode(const QString &lcHomePath, const QString &lpHomePath);

// The address that asks LiveContainer to install a file, or empty if the file is not an absolute path to an .ipa.
// handleURL() reads the value of "url" with URLComponents.queryItems, which decodes it once, and passes it to
// URL(string:) (LiveContainerSwiftUI/Views/AppList/LCAppListOperations.swift:581-592). So the file URL is encoded
// twice: a space becomes %20 in the file URL and %2520 in the query. Always the first LiveContainer, because a second
// one refuses installations (LCAppListOperations.swift:330-333).
QByteArray liveContainerInstallUrl(const QString &file);

// Switches to the list of apps of LiveContainer. LiveContainer asks the user first, unless its setting
// LCSwitchAppWithoutAsking is on (TweakLoader/UIKit+GuestHooks.m:100-104, 448-451).
inline constexpr char kLiveContainerListUrl[] = "livecontainer://livecontainer-launch?bundle-name=ui";

// Where LiveContainer shows a folder of OwlMate in the app Files, for example
// "LiveContainer › Data › Application › 1A2B… › Documents". Empty if the folder is not inside the Documents folder of
// LiveContainer, for example for a shared app, whose data lie in the app group and not in Files.
QString liveContainerFilesPlace(const QString &folder, const QString &lcHomePath);

// Deletes packages of OwlMate in the folder whose version is not newer than the running one: they are installed.
void removeInstalledPackages(const QString &folder, const QString &running);
