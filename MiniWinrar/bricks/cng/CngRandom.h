#pragma once
/// @file CngRandom.h
/// @brief Brick "random": IRandom on top of the Windows system CSPRNG (BCryptGenRandom).
///
/// Terms:
/// - CSPRNG: cryptographically secure pseudo-random number generator (unpredictable output).
///
/// Example:
/// @code
///   cng::CngRandom random;
///   std::uint8_t iv[16];
///   ErrorCode rc = random.Fill(MutableByteView(iv));
///
///   SecretBytes session_key(64);
///   rc = random.Fill(session_key.mutable_view());
/// @endcode
#include "core/Crypto.h"

namespace mwr
{
namespace cng
{

/// @brief IRandom brick: BCryptGenRandom with the system-preferred generator.
class CngRandom final : public IRandom
{
public:
    /// @name IRandom (documented in core/Crypto.h)
    /// @{
    ErrorCode Fill(MutableByteView out) const override;
    /// @}
};

}  // namespace cng
}  // namespace mwr
