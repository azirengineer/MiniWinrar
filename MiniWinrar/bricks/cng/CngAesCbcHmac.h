#pragma once
/// @file CngAesCbcHmac.h
/// @brief Brick "cipher suite" SymAlgo 2: AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC) with CNG.
///
///   ciphertext = AES-256-CBC(EncKey, IV, PKCS#7(plaintext))   IV random per chunk
///   tag        = HMAC-SHA256(MacKey, header || LE64(index) || u8(is_final) || IV || ciphertext)
///   session key (64 bytes) = EncKey (32) || MacKey (32)
///
/// Terms:
/// - AES: the standard block cipher; 256-bit key, works on 16-byte blocks.
/// - CBC (Cipher Block Chaining): AES mode where each block is mixed with the previous one.
/// - PKCS#7 padding: appends N bytes of value N (1..16) so the length is a multiple of 16.
/// - HMAC: a MAC built from a hash function (here SHA-256).
/// - Encrypt-then-MAC: encrypt first, then compute the MAC over the ciphertext; the reader
///   verifies the MAC before decrypting.
///
/// Example:
/// @code
///   cng::CngAesCbcHmacSuite suite;
///   algorithms.Add(suite);  // register in main()
///
///   SecretBytes key(suite.session_key_size());  // 64 bytes
///   random.Fill(key.mutable_view());
///   std::unique_ptr<IChunkCipher> cipher;
///   ErrorCode rc = suite.CreateCipher(key.view(), header_bytes, cipher);
///   SealedChunk sealed;
///   rc = cipher->Seal(0, true, plaintext, sealed);
/// @endcode
#include "core/Crypto.h"

namespace mwr
{
namespace cng
{

/// @brief ICipherSuite brick for SymAlgo 2 (see the file comment for the exact construction).
class CngAesCbcHmacSuite final : public ICipherSuite
{
public:
    static constexpr std::uint8_t kId = 2;          ///< SymAlgo byte.
    static constexpr std::size_t kEncKeySize = 32;  ///< AES-256 key.
    static constexpr std::size_t kMacKeySize = 32;  ///< HMAC-SHA256 key.
    static constexpr std::size_t kBlockSize = 16;   ///< AES block = IV size.
    static constexpr std::size_t kTagSize = 32;     ///< HMAC-SHA256 output.

    /// @name ICipherSuite (documented in core/Crypto.h)
    /// @{
    std::uint8_t id() const noexcept override
    {
        return kId;
    }
    std::string name() const override
    {
        return "aes256cbc-hmac";
    }
    std::string description() const override
    {
        return "AES-256-CBC + HMAC-SHA256 (Windows CNG)";
    }
    std::size_t session_key_size() const noexcept override
    {
        return kEncKeySize + kMacKeySize;
    }
    std::size_t iv_size() const noexcept override
    {
        return kBlockSize;
    }
    std::size_t tag_size() const noexcept override
    {
        return kTagSize;
    }
    /// @return true for a positive multiple of 16 (CBC works on whole blocks).
    bool IsValidChunkSize(std::uint32_t chunk_size) const noexcept override;
    /// @return true for 16..chunk_size+16 bytes in whole blocks (PKCS#7 always adds 1..16 bytes).
    bool IsValidCiphertextSize(std::uint32_t size, std::uint32_t chunk_size) const noexcept override;
    ErrorCode CreateCipher(ByteView session_key, ByteView header, std::unique_ptr<IChunkCipher>& out) const override;
    /// @}
};

}  // namespace cng
}  // namespace mwr
