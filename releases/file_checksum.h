// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>

#include <atomic>
#include <optional>

class QIODevice;

// SHA-256 of everything from the current position to the end, read in pieces. Empty if reading fails or it is
// cancelled. Takes a moment for large files, so it belongs into a thread of its own.
std::optional<QByteArray> sha256Of(QIODevice &file, const std::atomic_bool &cancelled);
