// SPDX-License-Identifier: GPL-3.0-or-later
#include "releases/release_signature.h"

#include <QByteArrayView>

// The header lacks the declaration for C++.
extern "C" {
#include <mbedtls/psa_util.h>
}
#include <psa/crypto.h>

#include <array>

namespace {

constexpr size_t kBits = 256;
// SubjectPublicKeyInfo of an uncompressed point on P-256 up to the point itself, see RFC 5480. Every such key begins
// exactly like this, so nothing else needs to be parsed.
constexpr QByteArrayView kKeyStart("\x30\x59\x30\x13\x06\x07\x2a\x86\x48\xce\x3d\x02\x01\x06\x08\x2a\x86\x48\xce\x3d\x03\x01\x07"
                                   "\x03\x42\x00\x04", 27);
constexpr qsizetype kPointBytes = 65; // 0x04 and both coordinates

// The point of the key, empty if it is none
QByteArray pointOf(const QByteArray &pem)
{
    const QByteArray begin = "-----BEGIN PUBLIC KEY-----";
    const QByteArray end = "-----END PUBLIC KEY-----";
    const qsizetype from = pem.indexOf(begin);
    const qsizetype to = pem.indexOf(end);
    if (from < 0 || to < from)
        return {};
    const QByteArray::FromBase64Result decoded = QByteArray::fromBase64Encoding(
        pem.sliced(from + begin.size(), to - from - begin.size()).simplified().replace(' ', ""), QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded || decoded.decoded.size() != kKeyStart.size() - 1 + kPointBytes || !decoded.decoded.startsWith(kKeyStart))
        return {};
    return decoded.decoded.sliced(kKeyStart.size() - 1);
}

} // namespace

SignatureCheck checkSignature(const QByteArray &text, const QByteArray &signature, const QByteArray &publicKey)
{
    const QByteArray point = pointOf(publicKey);
    if (point.isEmpty() || psa_crypto_init() != PSA_SUCCESS)
        return SignatureCheck::UnusableKey;
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attributes, kBits);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_VERIFY_MESSAGE);
    psa_set_key_algorithm(&attributes, PSA_ALG_ECDSA(PSA_ALG_SHA_256));
    mbedtls_svc_key_id_t key = MBEDTLS_SVC_KEY_ID_INIT;
    if (psa_import_key(&attributes, reinterpret_cast<const uint8_t *>(point.constData()), point.size(), &key) != PSA_SUCCESS)
        return SignatureCheck::UnusableKey;

    std::array<unsigned char, 2 * kBits / 8> raw{};
    size_t rawSize = 0;
    const bool readable = mbedtls_ecdsa_der_to_raw(kBits, reinterpret_cast<const unsigned char *>(signature.constData()),
                                                   signature.size(), raw.data(), raw.size(), &rawSize) == 0 && rawSize == raw.size();
    const bool valid = readable
        && psa_verify_message(key, PSA_ALG_ECDSA(PSA_ALG_SHA_256), reinterpret_cast<const uint8_t *>(text.constData()), text.size(),
                              raw.data(), raw.size()) == PSA_SUCCESS;
    psa_destroy_key(key);
    return valid ? SignatureCheck::Valid : SignatureCheck::Invalid;
}
