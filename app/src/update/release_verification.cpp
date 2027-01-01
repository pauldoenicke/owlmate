// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/release_verification.h"

#include "releases/checksum_list.h"
#include "releases/release_signature.h"
#include "update/app_release.h"

std::variant<QByteArray, UpdateError> checksumToExpect(const QByteArray &checksums, const QByteArray &signature,
                                                       const QByteArray &publicKey, const GitHubAsset &file)
{
    using enum UpdateError::Code;
    if (publicKey.isEmpty())
        return UpdateError{NoSigningKey, QStringLiteral("The app was built without a key")};
    if (signature.isEmpty())
        return UpdateError{NoSignature, kSignatureName};
    switch (checkSignature(checksums, signature, publicKey)) {
    case SignatureCheck::UnusableKey: return UpdateError{NoSigningKey, QStringLiteral("The key of the app is unusable")};
    case SignatureCheck::Invalid: return UpdateError{WrongSignature, kSignatureName};
    case SignatureCheck::Valid: break;
    }
    const std::optional<QHash<QString, QByteArray>> sums = readChecksums(checksums);
    if (!sums)
        return UpdateError{InvalidAnswer, QStringLiteral("Unreadable checksums")};
    const QByteArray expected = sums->value(file.name);
    if (expected.isEmpty())
        return UpdateError{NoChecksum, file.name};
    // Both come from GitHub, but only one of them is signed. If they differ, something has changed the file.
    if (!file.sha256.isEmpty() && file.sha256 != expected)
        return UpdateError{WrongChecksum, QStringLiteral("GitHub reports another checksum")};
    return expected;
}
