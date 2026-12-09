#pragma once
/// @file CngCommon.h
/// @brief Helpers shared by the files of the CNG brick (not used outside bricks/cng).
///
/// Terms:
/// - CNG (Cryptography API: Next Generation): the Windows crypto library (BCrypt* functions).
/// - Algorithm provider: a CNG handle for one algorithm (AES, SHA-256...), opened once.
///
/// Example (inside a cng brick):
/// @code
///   ErrorCode rc = cng::CheckLength(data.size(), "plaintext");  // before any CNG call
///   if (rc != ErrorCode::kOk)
///   {
///       return rc;
///   }
///   cng::Sha256Digest digest;
///   rc = cng::Sha256(data, digest);
///
///   UniqueAlgorithm aes;
///   rc = cng::OpenAlgorithm(BCRYPT_AES_ALGORITHM, 0, aes);  // closed automatically (RAII)
/// @endcode
#include <array>
#include <cstdint>
#include <windows.h>
#include <bcrypt.h>

#include "core/Bytes.h"
#include "core/Error.h"
#include "platform/windows/WinHandles.h"

namespace mwr
{
namespace cng
{

/// SHA-256 result (a "digest" is the fixed-size output of a hash function).
using Sha256Digest = std::array<std::uint8_t, 32>;

/// @brief CNG takes non-const input pointers but never writes through them.
PUCHAR InputPointer(ByteView data) noexcept;

/// @brief Checks that a buffer size fits the 32-bit ULONG length parameters of CNG/CryptoAPI.
/// @return kOk, or kInvalidArgument naming the buffer.
ErrorCode CheckLength(std::size_t size, const std::string& what);

/// @brief Size as ULONG.
/// @pre CheckLength(size) succeeded - every public function checks its inputs first; the other
///      sizes are small constants (keys, IVs, MACs, digests).
ULONG Length(std::size_t size) noexcept;

/// @brief Opens a CNG algorithm provider (BCryptOpenAlgorithmProvider).
ErrorCode OpenAlgorithm(LPCWSTR algorithm, ULONG flags, UniqueAlgorithm& out);

/// @brief Fills `out` with random bytes from the system CSPRNG (BCryptGenRandom).
ErrorCode SystemRandom(MutableByteView out);

/// @brief SHA-256 of `data`.
ErrorCode Sha256(ByteView data, Sha256Digest& out);

}  // namespace cng
}  // namespace mwr
