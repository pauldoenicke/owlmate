// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>

#include <optional>

// Reads a file such as SHA256SUMS, as sha256sum writes it: one line per file with 64 hexadecimal digits, two spaces
// or a space and a star, and the name. Empty lines are allowed. Empty if anything else is in it, or a name appears
// twice, because then it is not clear which line counts.
std::optional<QHash<QString, QByteArray>> readChecksums(const QByteArray &text);
