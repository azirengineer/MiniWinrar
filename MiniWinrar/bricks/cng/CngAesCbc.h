#pragma once
/// @file CngAesCbc.h
/// @brief Brick "cipher suite" SymAlgo 3: AES-256-CBC only, WITHOUT a MAC (MiniWinrar encrypt --no-mac),
///        plus the AES-CBC engine shared with SymAlgo 2 (CngAesCbcHmac).
///
///   ciphertext = AES-256-CBC(EncKey, IV, PKCS#7(plaintext))   IV random per chunk
///   session key (32 bytes) = EncKey
///   tag = none (0 bytes)
///
/// WARNING: without a MAC nothing detects a modified file. A changed byte decrypts to wrong data
/// without any error; flipping a ciphertext bit flips the matching bit of the next plaintext block
/// (CBC malleability); the header, chunk order and truncation are not authenticated; and a reader
/// that reports bad padding can be used as a "padding oracle" to recover plaintext. Use it only
/// when integrity is checked some other way. The default suite is SymAlgo 2 (with HMAC).
///
/// Terms:
/// - AES: the standard block cipher; 256-bit key, works on 16-byte blocks.
/// - CBC (Cipher Block Chaining): AES mode where each block is mixed with the previous one.
/// - PKCS#7 padding: appends N bytes of value N (1..16) so the length is a multiple of 16.
/// - Malleability: an attacker can change the ciphertext so that the plaintext changes in a
///   predictable way, without knowing the key.
/// - Padding oracle: an attack that learns the plaintext from whether a modified ciphertext has
///   valid padding.
///
/// Example:
/// @code
///   cng::CngAesCbcSuite suite;
///   algorithms.Add(suite);  // register in main() so archives with SymAlgo 3 can be read
///
///   SecretBytes key(suite.session_key_size());  // 32 bytes
///   random.Fill(key.mutable_view());
///   std::unique_ptr<IChunkCipher> cipher;
///   ErrorCode rc = suite.CreateCipher(key.view(), header_bytes, cipher);
///   SealedChunk sealed;
///   rc = cipher->Seal(0, true, plaintext, sealed);  // sealed.tag stays empty
/// @endcode
#include <cstdint>
#include <vector>

#include "bricks/cng/CngCommon.h"
#include "core/Crypto.h"

namespace mwr
{
namespace cng
{

/// @brief An AES-256 key in CBC mode with PKCS#7 padding (used by SymAlgo 2 and 3).
class AesCbcKey
{
public:
    static constexpr std::size_t kKeySize = 32;    ///< AES-256 key.
    static constexpr std::size_t kBlockSize = 16;  ///< AES block = IV size.

    AesCbcKey() = default;
    AesCbcKey(const AesCbcKey&) = delete;
    AesCbcKey& operator=(const AesCbcKey&) = delete;

    /// @brief Opens CNG AES in CBC mode and imports the key.
    /// @param[in] key kKeySize bytes.
    ErrorCode Init(ByteView key);

    /// @brief Encrypts with PKCS#7 padding (always adds 1..16 bytes).
    /// @param[in]  iv         kBlockSize bytes.
    /// @param[in]  plaintext  Any length up to the ULONG limit minus one block.
    /// @param[out] ciphertext Resized to the padded length.
    ErrorCode Encrypt(ByteView iv, ByteView plaintext, std::vector<std::uint8_t>& ciphertext) const;

    /// @brief Decrypts and removes the PKCS#7 padding.
    /// @param[in]  iv         kBlockSize bytes.
    /// @param[in]  ciphertext A positive multiple of kBlockSize.
    /// @param[in]  index      Chunk index, only used in error messages.
    /// @param[out] plaintext  The data without padding.
    /// @return kOk, or kInvalidData for a bad length or bad padding.
    ErrorCode Decrypt(ByteView iv, ByteView ciphertext, std::uint64_t index,
                      std::vector<std::uint8_t>& plaintext) const;

private:
    UniqueAlgorithm algorithm_;  ///< CNG AES provider in CBC mode.
    UniqueKey key_;              ///< The key imported into CNG.
};

/// @brief ICipherSuite brick for SymAlgo 3 (see the file comment and its WARNING).
class CngAesCbcSuite final : public ICipherSuite
{
public:
    static constexpr std::uint8_t kId = 3;  ///< SymAlgo byte.

    /// @name ICipherSuite (documented in core/Crypto.h)
    /// @{
    std::uint8_t id() const noexcept override
    {
        return kId;
    }
    std::string name() const override
    {
        return "aes256cbc";
    }
    std::string description() const override
    {
        return "AES-256-CBC, no MAC - modifications are NOT detected (Windows CNG)";
    }
    std::size_t session_key_size() const noexcept override
    {
        return AesCbcKey::kKeySize;
    }
    std::size_t iv_size() const noexcept override
    {
        return AesCbcKey::kBlockSize;
    }
    /// @return 0: chunks carry no tag.
    std::size_t tag_size() const noexcept override
    {
        return 0;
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
