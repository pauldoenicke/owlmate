// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "releases/github_release.h"
#include "releases/update_error.h"

#include <QByteArray>

#include <variant>

// Whether a release may be installed at all: the checksums are signed with the key of the app, and they name the file
// with the same checksum that GitHub reports, if GitHub reports one. Returns the checksum that the file must have.
std::variant<QByteArray, UpdateError> checksumToExpect(const QByteArray &checksums, const QByteArray &signature,
                                                       const QByteArray &publicKey, const GitHubAsset &file);
