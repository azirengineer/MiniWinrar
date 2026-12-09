#include "bricks/cng/CngAesCbc.h"

#include <array>
#include <cstring>
#include <memory>
#include <string>

#include "platform/windows/WinError.h"

namespace mwr
{
namespace cng
{

// ------------------------------------------------------------------------------------- AesCbcKey

ErrorCode AesCbcKey::Init(ByteView key)
{
    if (key.size() != kKeySize)
    {
        return SetError(ErrorCode::kInvalidArgument,
                        "AES key must be " + std::to_string(kKeySize) + " bytes, got " + std::to_string(key.size()));
    }
    ErrorCode rc = OpenAlgorithm(BCRYPT_AES_ALGORITHM, 0, algorithm_);
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    NTSTATUS status = BCryptSetProperty(algorithm_.get(), BCRYPT_CHAINING_MODE,
                                        reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_CBC)),
                                        sizeof(BCRYPT_CHAIN_MODE_CBC), 0);
    if (!BCRYPT_SUCCESS(status))
    {
        return SetNtStatusError("Set AES chaining mode", status);
    }
    status =
        BCryptGenerateSymmetricKey(algorithm_.get(), key_.Put(), nullptr, 0, InputPointer(key), Length(key.size()), 0);
    if (!BCRYPT_SUCCESS(status))
    {
        return SetNtStatusError("Import AES key", status);
    }
    return ErrorCode::kOk;
}

ErrorCode AesCbcKey::Encrypt(ByteView iv, ByteView plaintext, std::vector<std::uint8_t>& ciphertext) const
{
    // Room for up to 16 bytes of padding must remain below the ULONG limit.
    ErrorCode rc = CheckLength(plaintext.size() + kBlockSize, "Chunk plaintext");
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (iv.size() != kBlockSize)
    {
        return SetError(ErrorCode::kInternalError, "AES-CBC IV has a wrong size");
    }
    // BCRYPT_BLOCK_PADDING applies PKCS#7: always 1..16 bytes of padding.
    const std::size_t padded = plaintext.size() + (kBlockSize - plaintext.size() % kBlockSize);
    ciphertext.resize(padded);
    std::array<std::uint8_t, kBlockSize> iv_work{};  // CBC updates the IV buffer in place
    std::memcpy(iv_work.data(), iv.data(), kBlockSize);
    ULONG written = 0;
    const NTSTATUS status =
        BCryptEncrypt(key_.get(), InputPointer(plaintext), Length(plaintext.size()), nullptr, iv_work.data(),
                      Length(iv_work.size()), ciphertext.data(), Length(padded), &written, BCRYPT_BLOCK_PADDING);
    if (!BCRYPT_SUCCESS(status))
    {
        return SetNtStatusError("AES-CBC encryption", status);
    }
    if (written != padded)
    {
        return SetError(ErrorCode::kInternalError, "AES-CBC produced an unexpected ciphertext length");
    }
    return ErrorCode::kOk;
}

ErrorCode AesCbcKey::Decrypt(ByteView iv, ByteView ciphertext, std::uint64_t index,
                             std::vector<std::uint8_t>& plaintext) const
{
    ErrorCode rc = CheckLength(ciphertext.size(), "Chunk ciphertext");
    if (rc != ErrorCode::kOk)
    {
        return rc;
    }
    if (iv.size() != kBlockSize)
    {
        return SetError(ErrorCode::kInternalError, "AES-CBC IV has a wrong size");
    }
    if (ciphertext.empty() || ciphertext.size() % kBlockSize != 0)
    {
        return SetError(ErrorCode::kInvalidData, "Invalid ciphertext length in chunk " + std::to_string(index));
    }
    // BCRYPT_BLOCK_PADDING checks and removes the PKCS#7 padding.
    plaintext.resize(ciphertext.size());
    std::array<std::uint8_t, kBlockSize> iv_work{};
    std::memcpy(iv_work.data(), iv.data(), kBlockSize);
    ULONG written = 0;
    const NTSTATUS status = BCryptDecrypt(key_.get(), InputPointer(ciphertext), Length(ciphertext.size()), nullptr,
                                          iv_work.data(), Length(iv_work.size()), plaintext.data(),
                                          Length(plaintext.size()), &written, BCRYPT_BLOCK_PADDING);
    if (!BCRYPT_SUCCESS(status))
    {
        return SetError(ErrorCode::kInvalidData, "Invalid padding in chunk " + std::to_string(index));
    }
    plaintext.resize(written);
    return ErrorCode::kOk;
}

// --------------------------------------------------------------------------------- SymAlgo 3 suite

/// @brief The chunk cipher of SymAlgo 3: AES-256-CBC with a random IV per chunk, no tag.
class AesCbcPlainCipher final : public IChunkCipher
{
public:
    static ErrorCode Create(ByteView session_key, std::unique_ptr<IChunkCipher>& out)
    {
        std::unique_ptr<AesCbcPlainCipher> cipher(new AesCbcPlainCipher());
        ErrorCode rc = cipher->key_.Init(session_key);
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        out = std::move(cipher);
        return ErrorCode::kOk;
    }

    AesCbcPlainCipher(const AesCbcPlainCipher&) = delete;
    AesCbcPlainCipher& operator=(const AesCbcPlainCipher&) = delete;

    /// @brief Encrypts one chunk; index and is_final are not used (nothing is authenticated).
    ErrorCode Seal(std::uint64_t index, bool is_final, ByteView plaintext, SealedChunk& out) override
    {
        (void)index;
        (void)is_final;
        out.iv.resize(AesCbcKey::kBlockSize);
        out.tag.clear();
        ErrorCode rc = SystemRandom(MutableByteView(out.iv));
        if (rc != ErrorCode::kOk)
        {
            return rc;
        }
        return key_.Encrypt(ByteView(out.iv), plaintext, out.ciphertext);
    }

    /// @brief Decrypts one chunk WITHOUT any authenticity check.
    ErrorCode Open(std::uint64_t index, bool is_final, const SealedChunk& chunk,
                   std::vector<std::uint8_t>& plaintext) const override
    {
        (void)is_final;
        if (!chunk.tag.empty())
        {
            return SetError(ErrorCode::kInternalError, "SymAlgo 3 chunks have no tag");
        }
        return key_.Decrypt(ByteView(chunk.iv), ByteView(chunk.ciphertext), index, plaintext);
    }

private:
    AesCbcPlainCipher() = default;

    AesCbcKey key_;
};

bool CngAesCbcSuite::IsValidChunkSize(std::uint32_t chunk_size) const noexcept
{
    return chunk_size > 0 && chunk_size % AesCbcKey::kBlockSize == 0;
}

bool CngAesCbcSuite::IsValidCiphertextSize(std::uint32_t size, std::uint32_t chunk_size) const noexcept
{
    return size != 0 && size % AesCbcKey::kBlockSize == 0 &&
           size <= static_cast<std::uint64_t>(chunk_size) + AesCbcKey::kBlockSize;
}

ErrorCode CngAesCbcSuite::CreateCipher(ByteView session_key, ByteView header, std::unique_ptr<IChunkCipher>& out) const
{
    (void)header;  // nothing is authenticated, so the header is not needed
    return AesCbcPlainCipher::Create(session_key, out);
}

}  // namespace cng
}  // namespace mwr
