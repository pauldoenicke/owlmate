// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>

// The header lacks the declaration for C++.
extern "C" {
#include <mbedtls/psa_util.h>
}
#include <psa/crypto.h>

#include <array>

// A key pair on P-256 for one run of a test, made with Mbed TLS. No key of a test is ever stored in the repository.
class SigningKey
{
public:
    SigningKey()
    {
        if (psa_crypto_init() != PSA_SUCCESS)
            qFatal("No cryptography");
        psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
        psa_set_key_type(&attributes, PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
        psa_set_key_bits(&attributes, 256);
        psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE | PSA_KEY_USAGE_EXPORT);
        psa_set_key_algorithm(&attributes, PSA_ALG_ECDSA(PSA_ALG_SHA_256));
        if (psa_generate_key(&attributes, &key_) != PSA_SUCCESS)
            qFatal("No key");
    }
    ~SigningKey() { psa_destroy_key(key_); }
    SigningKey(const SigningKey &) = delete;
    SigningKey &operator=(const SigningKey &) = delete;

    // As "openssl ec -pubout" writes it
    QByteArray publicKey() const
    {
        std::array<uint8_t, 65> point{};
        size_t size = 0;
        if (psa_export_public_key(key_, point.data(), point.size(), &size) != PSA_SUCCESS || size != point.size())
            qFatal("No public key");
        const QByteArray der = QByteArray::fromHex("3059301306072a8648ce3d020106082a8648ce3d030107034200")
            + QByteArray(reinterpret_cast<const char *>(point.data()), point.size());
        QByteArray pem = "-----BEGIN PUBLIC KEY-----\n";
        const QByteArray base64 = der.toBase64();
        for (qsizetype start = 0; start < base64.size(); start += 64)
            pem += base64.mid(start, 64) + '\n';
        return pem + "-----END PUBLIC KEY-----\n";
    }

    // DER, as "openssl dgst -sha256 -sign" writes it
    QByteArray sign(const QByteArray &text) const
    {
        std::array<uint8_t, 64> raw{};
        size_t size = 0;
        if (psa_sign_message(key_, PSA_ALG_ECDSA(PSA_ALG_SHA_256), reinterpret_cast<const uint8_t *>(text.constData()), text.size(),
                             raw.data(), raw.size(), &size) != PSA_SUCCESS)
            qFatal("No signature");
        std::array<unsigned char, 80> der{};
        size_t derSize = 0;
        if (mbedtls_ecdsa_raw_to_der(256, raw.data(), size, der.data(), der.size(), &derSize) != 0)
            qFatal("No DER");
        return QByteArray(reinterpret_cast<const char *>(der.data()), static_cast<qsizetype>(derSize));
    }

private:
    mbedtls_svc_key_id_t key_ = MBEDTLS_SVC_KEY_ID_INIT;
};
