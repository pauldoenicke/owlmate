// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>

// Whether a signature fits a text, with ECDSA on the curve P-256 and SHA-256. That is what
// "openssl dgst -sha256 -sign" writes with such a key, see scripts/sign-release.sh.
enum class SignatureCheck {
    Valid,
    Invalid, // damaged, made with another key, or for another text
    UnusableKey, // not a public key on P-256 in PEM
};

// publicKey: PEM with "BEGIN PUBLIC KEY", signature: DER as OpenSSL writes it
SignatureCheck checkSignature(const QByteArray &text, const QByteArray &signature, const QByteArray &publicKey);
