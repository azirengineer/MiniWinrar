#pragma once
/// @file CngRsa.h
/// @brief Brick "key wrap" KeyWrapAlgo 1: RSA-OAEP-SHA256 keys with Windows CNG and CryptoAPI
///        (PEM/DER encoding). Requires Windows 8 or later (CNG_RSA_PRIVATE_KEY_BLOB encoding).
///
/// Key ID = first 16 bytes of SHA-256 over the canonical DER SubjectPublicKeyInfo.
///
/// Terms:
/// - RSA: public-key algorithm; what the public key encrypts only the private key decrypts.
/// - OAEP (Optimal Asymmetric Encryption Padding): the modern, secure padding for RSA encryption.
/// - PEM: Base64 text between "-----BEGIN ...-----" / "-----END ...-----" lines.
/// - DER: the binary encoding (ASN.1 Distinguished Encoding Rules) inside the PEM.
/// - SubjectPublicKeyInfo (SPKI): the standard DER structure holding an algorithm ID + public key.
/// - PKCS#8: the standard container for a private key ("-----BEGIN PRIVATE KEY-----").
///
/// Example:
/// @code
///   cng::CngRsaKeyFactory factory;
///
///   // New key pair (RSA-3072), export the public half as PEM.
///   std::unique_ptr<IPrivateKey> pair;
///   ErrorCode rc = factory.Generate(pair);
///   std::string pem;
///   rc = pair->public_key().ToPem(pem);
///
///   // Someone else's public key: read it, check the import rules, wrap a session key.
///   std::unique_ptr<IPublicKey> pub;
///   rc = factory.PublicFromPem(pem, pub);
///   rc = factory.CheckImport(*pub);  // kInvalidData when shorter than 2048 bits
///   std::vector<std::uint8_t> wrapped;
///   rc = pub->Wrap(session_key.view(), wrapped);
/// @endcode
#include <cstdint>

#include "core/Crypto.h"

namespace mwr
{
namespace cng
{

/// @brief IKeyFactory brick for KeyWrapAlgo 1: creates and reads RSA keys (PEM: SPKI / PKCS#8).
class CngRsaKeyFactory final : public IKeyFactory
{
public:
    static constexpr std::uint8_t kId = 1;               ///< KeyWrapAlgo byte.
    static constexpr std::uint32_t kMinBits = 2048;      ///< Smaller RSA keys are considered too weak.
    static constexpr std::uint32_t kDefaultBits = 3072;  ///< New key pairs: about 128-bit security.

    /// @name IKeyFactory (documented in core/Crypto.h)
    /// @{
    std::uint8_t id() const noexcept override
    {
        return kId;
    }
    std::string name() const override
    {
        return "rsa-oaep-sha256";
    }
    std::string description() const override
    {
        return "RSA-OAEP-SHA256 (Windows CNG, new keys RSA-" + std::to_string(kDefaultBits) + ")";
    }
    ErrorCode Generate(std::unique_ptr<IPrivateKey>& out) const override;
    ErrorCode PublicFromPem(const std::string& pem, std::unique_ptr<IPublicKey>& out) const override;
    ErrorCode PrivateFromPem(ByteView pem, std::unique_ptr<IPrivateKey>& out) const override;
    /// @return kInvalidData for keys shorter than kMinBits.
    ErrorCode CheckImport(const IPublicKey& key) const override;
    /// @}
};

}  // namespace cng
}  // namespace mwr
