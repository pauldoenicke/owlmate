// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>

#include <functional>

// iOS only: opens an address with UIApplication, for LiveContainer. done runs on the main thread, with true if iOS took
// the address.
void openIosUrl(const QByteArray &url, std::function<void(bool opened)> done);
