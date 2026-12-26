// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDateTime>
#include <QString>

// Why looking for a release or installing it has failed. The user interface translates the code. Shared by the updates
// of Stockfish and of the app.
struct UpdateError {
    enum class Code {
        NoConnection,
        ConnectionLost, // in the middle of a download, which can be continued
        InsecureConnection,
        RedirectRefused, // to a server that does not belong to GitHub
        RateLimited,
        ServerFailure,
        InvalidAnswer,
        NoFile, // for this system
        NoChecksum,
        WrongChecksum,
        TooLarge,
        DamagedArchive,
        UnsafeArchive, // contains links or paths that lead outside
        NoSpace,
        CannotWrite,
        TrialFailed,
        Busy, // Another window of the app is installing or removing a version.
        // Only for the app itself
        NoSigningKey, // The app contains no key to check releases with.
        NoSignature, // The release has no signature of its checksums.
        WrongSignature, // The signature does not fit the checksums or the key.
        StartFailed, // The new version did not start, the old one is back.
        Locked, // during a game against a friend or a presentation
    };
    Code code;
    QString details = {}; // for logs
    QDateTime retryAt = {}; // only for RateLimited, invalid if unknown
};
