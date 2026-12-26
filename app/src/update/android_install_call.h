// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// How C++ calls AppInstall.install() in packaging/android/src/io/github/pauldoenicke/owlmate/AppInstall.java. The
// signature is written out, so that a lookup never depends on how Qt guesses the types. tst_android_install_call
// compares both with the Java file on every system.
inline constexpr char kAppInstallClass[] = "io/github/pauldoenicke/owlmate/AppInstall";
inline constexpr char kAppInstallMethod[] = "install";
inline constexpr char kAppInstallSignature[] = "(Landroid/app/Activity;Ljava/lang/String;)I";

// The answers of the method. Zero is a failure, because a call that does not reach Java also returns zero.
enum class AndroidInstallAnswer : int { Failed = 0, HandedOver = 1, NeedsPermission = 2 };
