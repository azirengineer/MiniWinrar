#include "bricks/cng/CngAesCbcHmac.h"

#include <array>
#include <cstring>

#include "bricks/cng/CngAesCbc.h"
#include "bricks/cng/CngCommon.h"
#include "platform/windows/WinError.h"

namespace mwr
{
namespace cng
{

constexpr std::size_t kBlockSize = CngAesCbcHmacSuite::kBlockSize;
constexpr std::size_t kEncKeySize = CngAesCbcHmacSuite::kEncKeySize;
constexpr std::size_t kMacKeySize = CngAesCbcHmacSuite::kMacKeySize;
constexpr std::size_t kTagSize = CngAesCbcHmacSuite::kTagSize;

/// @brief The chunk cipher for one session key.
class AesCbcHmacCipher final : public IChunkCipher
{
public:
    /// @brief Prepares AES and HMAC with the two halves of the session key.
    static ErrorCode Create(ByteView session_key, ByteView header, std::unique_ptr<IChunkCipher>& out)
    {
        if (session_key.size() != kEncKeySize + kMacKeySize)
        {
            return SetError(ErrorCode::kInvalidArgument, "Session key must be " +
                                                             std::to_string(kEncKeySize + kMacKeySize) +
                                                             " bytes, got " + std::to_string(session_key.size()));
        }
        ErrorCode rc = CheckLength(header.size(), "Header");
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        std::unique_ptr<AesCbcHmacCipher> cipher(new AesCbcHmacCipher());
        cipher->header_.assign(header.begin(), header.end());

        rc = cipher->aes_.Init(session_key.subspan(0, kEncKeySize));
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }

        rc = OpenAlgorithm(BCRYPT_SHA256_ALGORITHM, BCRYPT_ALG_HANDLE_HMAC_FLAG, cipher->hmac_algorithm_);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        std::memcpy(cipher->mac_key_.data(), session_key.data() + kEncKeySize, kMacKeySize);
        out = std::move(cipher);
        return ErrorCode::kOk;
    }

    /// @brief Wipes the MAC key from memory.
    ~AesCbcHmacCipher() override
    {
        SecureZero(MutableByteView(mac_key_));
    }
    AesCbcHmacCipher(const AesCbcHmacCipher&) = delete;
    AesCbcHmacCipher& operator=(const AesCbcHmacCipher&) = delete;

    ErrorCode Seal(std::uint64_t index, bool is_final, ByteView plaintext, SealedChunk& out) override
    {
        out.iv.resize(kBlockSize);
        out.tag.resize(kTagSize);
        ErrorCode rc = SystemRandom(MutableByteView(out.iv));
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        rc = aes_.Encrypt(ByteView(out.iv), plaintext, out.ciphertext);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        return ComputeMac(index, is_final, out, MutableByteView(out.tag));
    }

    ErrorCode Open(std::uint64_t index, bool is_final, const SealedChunk& chunk,
                   std::vector<std::uint8_t>& plaintext) const override
    {
        if (chunk.iv.size() != kBlockSize || chunk.tag.size() != kTagSize)
        {
            return SetError(ErrorCode::kInternalError, "Chunk IV or tag has a wrong size");
        }
        ErrorCode rc = CheckLength(chunk.ciphertext.size(), "Chunk ciphertext");
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        // 1. Authenticate first (Encrypt-then-MAC): nothing is decrypted before the MAC matches.
        std::array<std::uint8_t, kTagSize> expected{};
        ErrorCode status = ComputeMac(index, is_final, chunk, MutableByteView(expected));
        if (status != ErrorCode::kOk)
        {
            return status;
        }
        if (!ConstantTimeEquals(ByteView(expected), ByteView(chunk.tag)))
        {
            return SetError(ErrorCode::kAuthFailure, "Chunk " + std::to_string(index) +
                                                         " failed authentication - the file was modified, reordered, "
                                                         "truncated or is corrupt");
        }
        // 2. Decrypt; the PKCS#7 padding is checked and removed.
        return aes_.Decrypt(ByteView(chunk.iv), ByteView(chunk.ciphertext), index, plaintext);
    }

private:
    AesCbcHmacCipher() = default;

    /// @brief Computes HMAC over header || LE64(index) || u8(is_final) || IV || ciphertext.
    ErrorCode ComputeMac(std::uint64_t index, bool is_final, const SealedChunk& chunk, MutableByteView mac) const
    {
        std::array<std::uint8_t, 9> position{};
        for (std::size_t i = 0; i < 8; ++i)
        {
            position[i] = static_cast<std::uint8_t>(index >> (8 * i));
        }
        position[8] = is_final ? 1 : 0;

        UniqueHash hash;
        NTSTATUS status = BCryptCreateHash(hmac_algorithm_.get(), hash.Put(), nullptr, 0,
                                           const_cast<PUCHAR>(mac_key_.data()), Length(mac_key_.size()), 0);
        const ByteView parts[] = {ByteView(header_), ByteView(position), ByteView(chunk.iv),
                                  ByteView(chunk.ciphertext)};
        for (const ByteView& part : parts)
        {
            if (!BCRYPT_SUCCESS(status))
            {
                break;
            }
            status = BCryptHashData(hash.get(), InputPointer(part), Length(part.size()), 0);
        }
        if (BCRYPT_SUCCESS(status))
        {
            status = BCryptFinishHash(hash.get(), mac.data(), Length(mac.size()), 0);
        }
        if (!BCRYPT_SUCCESS(status))
        {
            return SetNtStatusError("HMAC-SHA256", status);
        }
        return ErrorCode::kOk;
    }

    AesCbcKey aes_;                   ///< EncKey in AES-256-CBC (shared engine, CngAesCbc.h).
    UniqueAlgorithm hmac_algorithm_;  ///< CNG SHA-256 provider in HMAC mode.
    std::array<std::uint8_t, kMacKeySize> mac_key_{};
    std::vector<std::uint8_t> header_;  ///< File header, authenticated in every chunk.
};

bool CngAesCbcHmacSuite::IsValidChunkSize(std::uint32_t chunk_size) const noexcept
{
    return chunk_size > 0 && chunk_size % kBlockSize == 0;
}

bool CngAesCbcHmacSuite::IsValidCiphertextSize(std::uint32_t size, std::uint32_t chunk_size) const noexcept
{
    return size != 0 && size % kBlockSize == 0 && size <= static_cast<std::uint64_t>(chunk_size) + kBlockSize;
}

ErrorCode CngAesCbcHmacSuite::CreateCipher(ByteView session_key, ByteView header,
                                           std::unique_ptr<IChunkCipher>& out) const
{
    return AesCbcHmacCipher::Create(session_key, header, out);
}

}  // namespace cng
}  // namespace mwr
